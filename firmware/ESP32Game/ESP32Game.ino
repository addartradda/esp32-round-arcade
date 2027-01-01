// Combined firmware for four games on the ESP32-S3 360x360 round display:
// Birds and Saws, Pinballvania, Pixel Flight and Picoblox. Boots into a
// game-selection menu. Double-click power key in a game returns to the menu;
// long-press (3 s) any screen opens a confirmation dialog that powers the
// display off when confirmed.
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "Arduino_GFX_Library.h"
#include "include/pin_config.h"
#include "include/PortScale.h"
#include "include/BoardRoundPanel.h"
#include "TouchDrvCSTXXX.hpp"
#include "sensor/imu/qmi8658/SensorQMI8658.hpp"

// ---------------------------------------------------------------------------
// Display: ST77916 360x360 QSPI + direct streaming push
// ---------------------------------------------------------------------------
static Arduino_DataBus *sBus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3, true);
static RoundDisplayPanel *panel = new RoundDisplayPanel(sBus);
class MinGfx {
public:
  void fillScreen(uint16_t c) { (void)c; }
};
static MinGfx gMinGfx;
static MinGfx *gfx = &gMinGfx;
#define C_BLACK 0x0000

#define FAST_PIX 4096
static spi_device_handle_t fastDev = nullptr;
static uint8_t *fastBuf[2] = {nullptr, nullptr};

static bool fastFlushInit() {
  spi_device_interface_config_t dc;
  memset(&dc, 0, sizeof(dc));
  dc.command_bits = 8;
  dc.address_bits = 24;
  dc.mode = 0;
  dc.clock_source = SPI_CLK_SRC_DEFAULT;
  dc.clock_speed_hz = 80 * 1000000;
  dc.spics_io_num = -1;
  dc.flags = SPI_DEVICE_HALFDUPLEX;
  dc.queue_size = 2;
  if (spi_bus_add_device(SPI2_HOST, &dc, &fastDev) != ESP_OK) { fastDev = nullptr; return false; }
  for (int i = 0; i < 2; i++) {
    fastBuf[i] = (uint8_t *)heap_caps_aligned_alloc(16, FAST_PIX * 2, MALLOC_CAP_DMA);
    if (!fastBuf[i]) { fastDev = nullptr; return false; }
  }
  return true;
}

static void powerConfirmOverlayRowSwapped(uint16_t *dst, int py, int x0, int w);

static void fastPushStreamRows(int x0, int y0, int w, int h, void (*fill)(uint16_t *dstSwapped, int y, int w, void *ctx), void *ctx) {
  if (!fill || w <= 0 || h <= 0 || (uint32_t)w > FAST_PIX) return;
  if (!fastDev) {
    static uint16_t tmp[360];
    if (w > 360) return;
    for (int y = 0; y < h; y++) {
      fill(tmp, y0 + y, w, ctx);
      for (int x = 0; x < w; x++) tmp[x] = (uint16_t)((tmp[x] >> 8) | (tmp[x] << 8));
      powerConfirmOverlayRowSwapped(tmp, y0 + y, x0, w);
      panel->draw16bitRGBBitmap(x0, y0 + y, tmp, w, 1);
    }
    return;
  }
  panel->startWrite();
  panel->writeAddrWindow(x0, y0, w, h);
  panel->endWrite();
  spi_device_acquire_bus(fastDev, portMAX_DELAY);
  digitalWrite(LCD_CS, LOW);
  static spi_transaction_ext_t tr[2];
  const int rowsPerChunk = (int)(FAST_PIX / (uint32_t)w);
  int bi = 0, inflight = 0;
  bool first = true;
  int y = 0;
  while (y < h) {
    int rows = h - y;
    if (rows > rowsPerChunk) rows = rowsPerChunk;
    if (inflight == 2) {
      spi_transaction_t *r;
      spi_device_get_trans_result(fastDev, &r, portMAX_DELAY);
      inflight--;
    }
    uint16_t *out = (uint16_t *)fastBuf[bi];
    for (int rr = 0; rr < rows; rr++) {
      uint16_t *row = out + (size_t)rr * w;
      fill(row, y0 + y + rr, w, ctx);
      powerConfirmOverlayRowSwapped(row, y0 + y + rr, x0, w);
    }
    spi_transaction_ext_t &t = tr[bi];
    memset(&t, 0, sizeof(t));
    if (first) {
      t.base.flags = SPI_TRANS_MODE_QIO;
      t.base.cmd = 0x32;
      t.base.addr = ST77916_QSPI_RAMWR_ADDR;
      first = false;
    } else {
      t.base.flags = SPI_TRANS_MODE_QIO | SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR | SPI_TRANS_VARIABLE_DUMMY;
    }
    t.base.tx_buffer = fastBuf[bi];
    t.base.length = (uint32_t)rows * (uint32_t)w * 16;
    if (spi_device_queue_trans(fastDev, (spi_transaction_t *)&t, portMAX_DELAY) == ESP_OK) inflight++;
    bi ^= 1;
    y += rows;
  }
  while (inflight) {
    spi_transaction_t *r;
    spi_device_get_trans_result(fastDev, &r, portMAX_DELAY);
    inflight--;
  }
  digitalWrite(LCD_CS, HIGH);
  spi_device_release_bus(fastDev);
}

static bool gPendingClear = false;
static void flushSync() {
  if (!gPendingClear || !panel) return;
  gPendingClear = false;
  panel->fillScreen(0);
}

// ---------------------------------------------------------------------------
// Shared runtime shims expected by the four game headers
// ---------------------------------------------------------------------------
#define WAIT_READY 0
#define WAIT_NOLINK 1
static bool page = 0, onWaitScreen = true, inNav = false, cruiseOn = false, sliding = false;
static bool fxOn = false, callOn = false, pairOn = false, uiLocked = false, bleConnected = false;
static bool needFlush = false, brightnessDimmed = false;
static uint8_t userBrightness = 200;
static unsigned long lastUserAt = 0;
static int rxHead = 0, rxTail = 0;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
volatile bool speakerMuted = false;
static volatile bool gMenuReturnRequested = false;
static inline int brightnessForcedValue() { return 0; }
static void bgmRequestStop() {}
static void standbyUiResetTouchState() {}
static void drawWaiting(int st) { (void)st; gMenuReturnRequested = true; }

static TouchDrvCST816 touch;
static bool touchOK = false;
static volatile bool touchIrq = false;
static bool touchSwallowUntilRelease = false;
static void IRAM_ATTR onTouchIrq() { touchIrq = true; }
static void touchInit() {
  pinMode(TP_INT, INPUT_PULLUP);
  touch.setPins(TP_RESET, TP_INT);
  touchOK = touch.begin(Wire, TOUCH_I2C_ADDR, IIC_SDA, IIC_SCL);
  Serial.println(touchOK ? "[branch] touch ok (CST816)" : "[branch] touch not found");
  if (touchOK) {
    touch.disableAutoSleep();
    attachInterrupt(TP_INT, onTouchIrq, FALLING);
  }
}
static void touchHealthTick(unsigned long now) {
  static unsigned long lastHealthAt = 0;
  if (now - lastHealthAt < 500UL) return;
  lastHealthAt = now;
  Wire.beginTransmission((uint8_t)TOUCH_I2C_ADDR);
  Wire.write((uint8_t)0xFE);
  Wire.write((uint8_t)0x01);
  if (Wire.endTransmission() != 0) {
    pinMode(TP_RESET, OUTPUT);
    digitalWrite(TP_RESET, LOW);
    delay(30);
    digitalWrite(TP_RESET, HIGH);
    delay(50);
    touchIrq = false;
  }
}
static inline void panelPointToLogical(int16_t &x, int16_t &y) {
  int16_t rx = x, ry = y;
  if (rx < 0) rx = 0;
  if (ry < 0) ry = 0;
  if (rx >= PANEL_WIDTH) rx = PANEL_WIDTH - 1;
  if (ry >= PANEL_HEIGHT) ry = PANEL_HEIGHT - 1;
  const int16_t sx = ry;
  const int16_t sy = PANEL_HEIGHT - 1 - rx;
  x = PortScale::touch(sx);
  y = PortScale::touch(sy);
}

#include "include/PowerConfirm.h"

// --- IMU (QMI8658) ---
static SensorQMI8658 hdImu;
static bool hdImuOK = false;
static bool hdAwake = true;
static uint32_t hdResumeAt = 0;
static void hdSuspend() {
  if (!hdImuOK || !hdAwake) return;
  hdImu.disableAccel();
  hdImu.disableGyro();
  hdAwake = false;
}
static void hdResume() {
  if (!hdImuOK || hdAwake) return;
  const uint32_t now = millis();
  if (hdResumeAt && now - hdResumeAt < 1000) return;
  hdResumeAt = now;
  const bool okA = hdImu.enableAccel();
  const bool okG = hdImu.enableGyro();
  hdAwake = okA && okG;
  if (hdAwake) hdResumeAt = 0;
}
static void headingInit() {
  auto probe = [](uint8_t a) {
    Wire.beginTransmission(a);
    return Wire.endTransmission() == 0;
  };
  uint8_t addr = 0;
  if (probe(QMI8658_H_SLAVE_ADDRESS)) addr = QMI8658_H_SLAVE_ADDRESS;
  else if (probe(QMI8658_L_SLAVE_ADDRESS)) addr = QMI8658_L_SLAVE_ADDRESS;
  if (!addr) { hdImuOK = false; Serial.println("[branch] QMI8658 not found"); return; }
  if (!hdImu.begin(Wire, addr, IIC_SDA, IIC_SCL)) { hdImuOK = false; Serial.println("[branch] QMI8658 begin failed"); return; }
  hdImu.configAccel(SensorQMI8658::AccelRange::FS_4G,
                    SensorQMI8658::AccelODR::ODR_112Hz,
                    SensorQMI8658::LpfMode::MODE_2);
  hdImu.configGyro(SensorQMI8658::GyroRange::FS_512DPS,
                   SensorQMI8658::GyroODR::ODR_112Hz,
                   SensorQMI8658::LpfMode::MODE_2);
  hdImuOK = hdImu.enableAccel() && hdImu.enableGyro();
  hdAwake = hdImuOK;
  hdResumeAt = 0;
  Serial.printf("[branch] QMI8658 addr=0x%02X chip=0x%02X ok=%d\n", addr, hdImu.getChipID(), (int)hdImuOK);
  if (hdImuOK) delay(120);
}

// --- audio kick (BAS / PINBALL synth tasks) ---
static volatile bool gAudKick = false;
void beepKickBasAudio() { gAudKick = true; }

// ---------------------------------------------------------------------------
// All four games share one runtime
// ---------------------------------------------------------------------------
#include "games/BasGame.h"
#include "games/PinballGame.h"
#include "games/PixelFlightGame.h"
#include "games/PicobloxGame.h"

static void powerConfirmStopAudio() {
  basAudioEngineStop();
  pinAudioEngineStop();
  pfAudioEngineStop();
  pbAudioEngineStop();
}

// Boot game-selection menu (included last so it can call game launch APIs).
#include "include/GameMenu.h"

// ---------------------------------------------------------------------------
// Audio task: services whichever game is currently active
// ---------------------------------------------------------------------------
static void branchAudioTask(void *arg) {
  (void)arg;
  for (;;) {
    if (gAudKick) {
      gAudKick = false;
      if (basGameActive() && basAudioWanted()) basAudioServiceRun();
      else if (pinballGameActive() && pinAudioWanted()) pinAudioServiceRun();
      else if (pixelFlightActive() && pfAudioWanted()) pfAudioServiceRun();
      else if (picobloxActive() && pbAudioWanted()) pbAudioServiceRun();
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// ---------------------------------------------------------------------------
// Screenshot export over USB serial (P command, 360x360 raw RGB565)
// ---------------------------------------------------------------------------
static const uint16_t *branchPrepareSnapshot() {
  if (basGameActive()) { basGamePrepareSnapshot(); return basGameViewPtr(); }
  if (pinballGameActive()) { pinballGamePrepareSnapshot(); return pinballGameViewPtr(); }
  if (pixelFlightActive()) { pixelFlightPrepareSnapshot(); return pixelFlightViewPtr(); }
  if (picobloxActive()) { picobloxPrepareSnapshot(); return picobloxViewPtr(); }
  if (roundMenuActive()) return roundMenuPrepareSnapshot();
  return nullptr;
}
static void sendScreenshot() {
  const uint16_t *fb = branchPrepareSnapshot();
  if (!fb) { Serial.println("[branch] no snapshot"); return; }
  const int w = 360, h = 360;
  uint16_t *fbMut = (uint16_t *)fb;
  powerConfirmApplySnapshot(fbMut, w, h);
  const size_t total = (size_t)w * h * 2;
  Serial.setTxTimeoutMs(5000);
  Serial.printf("===SHOT-BEGIN w=%d h=%d bpp=16 fmt=rgb565 bytes=%u===\n", w, h, (unsigned)total);
  Serial.flush();
  const uint8_t *p = (const uint8_t *)fb;
  for (size_t i = 0; i < total; i += 1024) {
    size_t n = total - i; if (n > 1024) n = 1024;
    Serial.write(p + i, n);
    if ((i & 0x3FFF) == 0) { Serial.flush(); delay(1); }
  }
  Serial.flush();
  Serial.printf("\n===SHOT-END===\n");
  Serial.flush();
  Serial.setTxTimeoutMs(0);
}

// ---------------------------------------------------------------------------
// Serial debug commands (development / diagnostics)
// ---------------------------------------------------------------------------
static void handleCmd(char *line) {
  if (!strcmp(line, "#BRANCH?") || !strcmp(line, "#BRANCH")) {
    Serial.printf("BRANCH combined=1 menu=%d bas=%d pinball=%d pixelflight=%d picoblox=%d pwr=%d heap_int=%u psram=%u\n",
                  (int)roundMenuActive(), (int)basGameActive(), (int)pinballGameActive(), (int)pixelFlightActive(),
                  (int)picobloxActive(), (int)powerConfirmActive(),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return;
  }
  if (!strcmp(line, "#MENU?") || !strcmp(line, "#MENU")) {
    Serial.printf("MENU active=%d pressed=%d pwr=%d\n", (int)roundMenuActive(), (int)gRoundMenuPressed, (int)powerConfirmActive());
    return;
  }
  if (!strncmp(line, "#MENU,", 6)) {
    const int idx = atoi(line + 6);
    if (idx < 0 || idx >= RM_CARD_COUNT) { Serial.println("MENU bad index"); return; }
    if (basGameActive() || pinballGameActive() || pixelFlightActive() || picobloxActive()) { Serial.println("MENU busy"); return; }
    roundMenuEnter();
    roundMenuLaunch((uint8_t)idx);
    return;
  }
  if (!strcmp(line, "#PWR?") || !strcmp(line, "#PWR")) {
    Serial.printf("PWR dialog=%d dirty=%d pressed=%d await=%d held=%lu\n",
                  (int)powerConfirmActive(), (int)gPowerDialogDirty, (int)gPowerDialogPressed,
                  (int)gPowerDialogAwaitRelease, (unsigned long)(millis() - gPowerKeyDownAt));
    return;
  }
  if (!strcmp(line, "#PWR,OPEN")) {
    powerConfirmOpenDialog();
    Serial.println("PWR_OPEN");
    return;
  }
  if (!strcmp(line, "#PWR,CANCEL")) {
    if (powerConfirmActive()) {
      gPowerDialogActive = false;
      gPowerDialogDirty = true;
      Serial.println("PWR_CANCEL");
    }
    return;
  }
  if (!strcmp(line, "#GAME") || !strcmp(line, "#GAME?")) { basGamePrintState(); return; }
  if (!strcmp(line, "#GAME,1")) { basGameStart(); Serial.println("GAME_START_REQ"); return; }
  if (!strcmp(line, "#GAME,0")) { basGameExit(); Serial.println("GAME_EXIT_REQ"); return; }
  if (!strcmp(line, "#GAMEPWR")) { basGameDebugPowerTap(); Serial.printf("GAMEPWR active=%d\n", (int)basGameActive()); return; }
  {
    int gx, gy, gd;
    if (sscanf(line, "#GAMETOUCH,%d,%d,%d", &gx, &gy, &gd) == 3) { basGameDebugTouch(gx, gy, gd); return; }
  }
  if (!strcmp(line, "#PINGAME") || !strcmp(line, "#PINGAME?")) { pinballGamePrintState(); return; }
  if (!strcmp(line, "#PINGAME,1")) { pinballGameStart(); Serial.println("PINGAME_START_REQ"); return; }
  if (!strcmp(line, "#PINGAME,0")) { pinballGameExit(); Serial.println("PINGAME_EXIT_REQ"); return; }
  if (!strcmp(line, "#PINGAME,TAP")) { pinballGameDebugTap(); return; }
  if (!strcmp(line, "#PINGAME,RESET")) { pinballGameResetProgress(); return; }
  if (!strcmp(line, "#PINGAME,WIPE")) { pinballGameWipeProgress(); return; }
  if (!strcmp(line, "#PINGAME,NVS?")) { pinballGameDebugNvsRead(); return; }
  if (!strncmp(line, "#PINGAME,SAVE,", 14)) {
    int lv = 1, ngp = 0;
    float gt = 0.0f;
    if (sscanf(line, "#PINGAME,SAVE,%d,%d,%f", &lv, &ngp, &gt) == 3) pinballGameDebugNvsSave(lv, ngp, gt);
    else Serial.println("PINGAME_NVS_SAVE bad args");
    return;
  }
  if (!strncmp(line, "#PINGAME,LEVEL,", 15)) { pinballGameDebugLevel(atoi(line + 15)); return; }
  {
    int gx, gy, gd;
    if (sscanf(line, "#PINGAMETOUCH,%d,%d,%d", &gx, &gy, &gd) == 3) { pinballGameDebugTouch(gx, gy, gd); return; }
  }
  if (!strncmp(line, "#PINGAMETILT,", 13)) { pinballGameDebugTilt(line + 13); return; }
  if (!strncmp(line, "#PINGAMEGRAV,", 13)) { pinballGameDebugGrav(line + 13); return; }
  if (!strncmp(line, "#PINGAMEROT,", 12)) { pinballGameDebugRot(line + 12); return; }
  if (!strncmp(line, "#PINGAMEDROP,", 13)) { pinballGameDebugDrop(atoi(line + 13)); return; }
  if (!strcmp(line, "#PINGAMEPWR")) { pinballGameDebugPowerTap(); Serial.printf("PINGAMEPWR active=%d\n", (int)pinballGameActive()); return; }
  if (!strcmp(line, "#PF") || !strcmp(line, "#PF?")) { pixelFlightPrintState(); return; }
  if (!strcmp(line, "#PF,1")) { pixelFlightStart(); Serial.println("PF_START_REQ"); return; }
  if (!strcmp(line, "#PF,0")) { pixelFlightExit(); Serial.println("PF_EXIT_REQ"); return; }
  if (!strcmp(line, "#PF,VIEW")) { pixelFlightDebugView(-1); return; }
  if (!strncmp(line, "#PF,VIEW,", 9)) { pixelFlightDebugView(atoi(line + 9)); return; }
  if (!strncmp(line, "#PF,DAY,", 8)) { pixelFlightDebugDay(atoi(line + 8)); return; }
  if (!strncmp(line, "#PF,WING,", 9)) { pixelFlightDebugWing(atoi(line + 9)); return; }
  {
    int gx, gy, gd;
    if (sscanf(line, "#PF,TOUCH,%d,%d,%d", &gx, &gy, &gd) == 3) { pixelFlightDebugTouch(gx, gy, gd); return; }
  }
  if (!strcmp(line, "#PF,STUNT")) { pixelFlightDebugStunt(); return; }
  if (!strcmp(line, "#PF,RESTART")) { pixelFlightDebugRestart(); Serial.println("PF_RESTART"); return; }
  if (!strcmp(line, "#PF,HIT")) { pixelFlightDebugHit(); return; }
  if (!strcmp(line, "#PF,KILL")) { pixelFlightDebugKill(); return; }
  if (!strcmp(line, "#PF,SPAWN")) { pixelFlightDebugSpawn(); return; }
  if (!strncmp(line, "#PF,FOE,FRONT,", 14)) { pixelFlightDebugFoeFront(atof(line + 14)); return; }
  if (!strncmp(line, "#PF,FOE,AT,", 11)) {
    float fd = 80.0f, fr = 0.0f;
    if (sscanf(line, "#PF,FOE,AT,%f,%f", &fd, &fr) == 2) pixelFlightDebugFoeAt(fd, fr);
    return;
  }
  if (!strncmp(line, "#PF,FOE,AI,", 11)) {
    float fd = 120.0f, fr = 0.0f;
    if (sscanf(line, "#PF,FOE,AI,%f,%f", &fd, &fr) == 2) pixelFlightDebugFoeAI(fd, fr);
    return;
  }
  {
    int mx = 0, my = 0;
    if (sscanf(line, "#PF,TOUCHMOVE,%d,%d", &mx, &my) == 2) { pixelFlightDebugTouchMove(mx, my); return; }
  }
  if (!strncmp(line, "#PF,FOE,CHASE,", 14)) { pixelFlightDebugFoeChase(atof(line + 14)); return; }
  if (!strcmp(line, "#PF,EMSL")) { pixelFlightDebugEnemyMissile(); return; }
  if (!strcmp(line, "#PF,FOE?")) { pixelFlightDebugFoeDump(); return; }
  {
    float ax = 0, ay = 9.8f, az = 0;
    if (sscanf(line, "#PF,IMU,GRAV,%f,%f,%f", &ax, &ay, &az) == 3) { pixelFlightDebugImuGrav(ax, ay, az); return; }
  }
  if (!strcmp(line, "#PF,IMU,CAL")) { pixelFlightDebugImuCal(); return; }
  if (!strcmp(line, "#PF,IMU,CLR")) { pixelFlightDebugImuClr(); return; }
  if (!strcmp(line, "#PF,IMU,0")) { pixelFlightDebugImuOn(0); return; }
  if (!strcmp(line, "#PF,IMU,1")) { pixelFlightDebugImuOn(1); return; }
  if (!strcmp(line, "#PFPWR")) { pixelFlightDebugPowerTap(); Serial.printf("PFPWR active=%d\n", (int)pixelFlightActive()); return; }
  if (!strcmp(line, "#PBL") || !strcmp(line, "#PBL?")) { picobloxPrintState(); return; }
  if (!strcmp(line, "#PBL,1")) { picobloxStart(); Serial.println("PBL_START_REQ"); return; }
  if (!strcmp(line, "#PBL,0")) { picobloxExit(); Serial.println("PBL_EXIT_REQ"); return; }
  if (!strncmp(line, "#PBL,STAGE,", 11)) { picobloxDebugStage(atoi(line + 11)); return; }
  if (!strncmp(line, "#PBL,SWIPE,", 11)) {
    int sx = 0, sy = 0;
    if (sscanf(line, "#PBL,SWIPE,%d,%d", &sx, &sy) == 2) picobloxDebugSwipe(sx, sy);
    else Serial.println("PBL_SWIPE bad args");
    return;
  }
  if (!strncmp(line, "#PBL,TOUCH,", 11)) {
    int gx = 0, gy = 0, gd = 0;
    if (sscanf(line, "#PBL,TOUCH,%d,%d,%d", &gx, &gy, &gd) == 3) picobloxDebugTouch(gx, gy, gd);
    else Serial.println("PBL_TOUCH bad args");
    return;
  }
  if (!strcmp(line, "#PBL,ZOOM")) { picobloxDebugZoom(); return; }
  if (!strcmp(line, "#PBL,CUBE")) { picobloxDebugToggleCube(); return; }
  if (!strcmp(line, "#PBL,RESET")) { picobloxDebugReset(); return; }
  if (!strncmp(line, "#PBL,SFX,", 9)) { picobloxDebugSfx(atoi(line + 9)); return; }
  if (!strcmp(line, "#PBL,PWR")) { picobloxDebugPowerTap(); Serial.printf("PBLPWR active=%d\n", (int)picobloxActive()); return; }
}

// ---------------------------------------------------------------------------
// setup / loop
// ---------------------------------------------------------------------------
void setup() {
  boardPowerInit();
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  Wire.begin(IIC_SDA, IIC_SCL);
  touchInit();
  if (touchOK) Wire.setClock(400000);
  headingInit();
  Wire.setClock(400000);
  boardBrightnessInit();
  boardBrightness(0);
  bool ok = panel->begin(80000000);
  Serial.printf("[branch] panel begin=%d size=%dx%d\n", (int)ok, PANEL_WIDTH, PANEL_HEIGHT);
  if (!ok) { while (true) delay(1000); }
  bool ff = fastFlushInit();
  Serial.printf("[branch] fastFlush=%d\n", (int)ff);
  gPendingClear = false;
  panel->fillScreen(0);
  boardBrightness(userBrightness);
  xTaskCreatePinnedToCore(branchAudioTask, "gaudio", 4096, nullptr, 2, nullptr, 0);
  Serial.printf("[branch] combined arcade boot heap int=%u psram=%u\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  roundMenuEnter();
}

void loop() {
  if (Serial.available() && Serial.peek() == 'P' && !gPendingClear) {
    // P alone = screenshot request (commands start with '#', never 'P')
    Serial.read();
    sendScreenshot();
  }
  static char cmd[96];
  static int ci = 0;
  while (Serial.available()) {
    int c = Serial.read();
    if (c < 0) break;
    if (c == '\r') continue;
    if (c == '\n') {
      cmd[ci] = 0;
      if (ci > 0) handleCmd(cmd);
      ci = 0;
    } else if (ci < (int)sizeof(cmd) - 1) {
      cmd[ci++] = (char)c;
    }
  }
  if (basGameActive()) {
    gRoundMenuActive = false;
    basGameLoop();
  } else if (pinballGameActive()) {
    gRoundMenuActive = false;
    pinballGameLoop();
  } else if (pixelFlightActive()) {
    gRoundMenuActive = false;
    pixelFlightLoop();
  } else if (picobloxActive()) {
    gRoundMenuActive = false;
    picobloxLoop();
  }
  if (gMenuReturnRequested) {
    gMenuReturnRequested = false;
    if (basGameActive()) basGameExit();
    if (pinballGameActive()) pinballGameExit();
    if (pixelFlightActive()) pixelFlightExit();
    if (picobloxActive()) picobloxExit();
    if (!basGameActive() && !pinballGameActive() && !pixelFlightActive() && !picobloxActive()) {
      roundMenuEnter();
    }
  } else if (!basGameActive() && !pinballGameActive() && !pixelFlightActive() && !picobloxActive() && !roundMenuActive()) {
    roundMenuEnter();
  } else if (roundMenuActive()) {
    roundMenuLoop();
  }
  delay(1);
}
