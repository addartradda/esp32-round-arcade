#pragma once
// Picoblox - native C++ port of the PICO-8 block-rolling puzzle by sunjon (Senghan Bright)
// for the ESP32-S3 360x360 round display. Original game/sfx: Damien Clarke.
// 128x128 internal framebuffer, 3x point-to-point output cropped to 360x360.
// Touch controls: diagonal swipes = arrows (NW=left, NE=up, SE=right, SW=down),
// double-tap = toggle zoom, single tap = switch the active cube after a split.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <Preferences.h>
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "../resources/PicobloxAssets.h"

bool picobloxActive();
void picobloxStart();
void picobloxExit();
void picobloxLoop();
void picobloxPrepareSnapshot();
const uint16_t *picobloxViewPtr();
void picobloxPrintState();
void picobloxDebugTouch(int x, int y, int down);
void picobloxDebugSwipe(int dx, int dy);
void picobloxDebugStage(int stage);
void picobloxDebugZoom();
void picobloxDebugToggleCube();
void picobloxDebugReset();
void picobloxDebugSfx(int id);
void picobloxDebugPowerTap();

#define PB_LW 128
#define PB_LH 128
#define PB_SCALE 3
#define PB_CROP 12
#define PB_LOG_CROP 4
#define PB_VIEW 360
#define PB_MAX_W 16
#define PB_MAX_H 12
#define PB_MAX_CELLS 192
#define PB_MAX_BRIDGES 40
#define PB_MAX_GROUPS 24

#define PB_FRAME_US 16667U
#define PB_ROLL_STEPS 13
#define PB_ROLL_STEP 0.075f
#define PB_TIP_STEP 0.05f
#define PB_FALL_ACCEL_STEP 0.08f
#define PB_FALL_SPEED_STEP 0.05f
#define PB_FALL_GRAVITY 0.12f
#define PB_FALL_END_NL 35
#define PB_LOSE_HOLD_FRAMES 20
#define PB_FRAGILE_FRAMES 6
#define PB_WIN_FRAMES 120
#define PB_WIN_PAUSE_FRAMES 6
#define PB_WIN_SINK_STEP 0.04f
#define PB_WIN_SINK_MAX 2.5f
#define PB_ZOOM_NORMAL 1.0f
#define PB_ZOOM_OUT 0.5f
#define PB_Z_UNIT 16.0f
#define PB_HALF_PI 1.5707963267948966f
#define PB_DOUBLE_TAP_MS 500U
#define PB_SINGLE_TAP_MS 548U
#define PB_HINT_FRAMES 70U

enum PbOrient : uint8_t { PB_UP = 0, PB_X = 1, PB_Y = 2 };
enum PbState : uint8_t { PB_PLAY = 0, PB_FALL = 1, PB_WIN = 2, PB_CLEAR = 3 };
enum PbSupport : uint8_t { PB_SUP_NORMAL = 0, PB_SUP_PARTIAL = 1, PB_SUP_VOID = 2 };
enum PbFallMode : uint8_t { PB_FALL_STRAIGHT = 0, PB_FALL_TUMBLE = 1 };

struct PbVec3 { float x, y, z; };

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
static bool gPbActive = false;
static bool gPbNeedInit = false;
static uint16_t *pbFb = nullptr;
static uint16_t *pbViewMem = nullptr;

static uint8_t pbStageNum = 1;
static const PbStage *pbStage = nullptr;
static uint8_t pbW = 0, pbH = 0;
static uint8_t pbTile[PB_MAX_CELLS];
static uint8_t pbSolid[PB_MAX_CELLS];
static uint8_t pbStartX = 0, pbStartY = 0;

static bool pbSplit = false;
static uint8_t pbOrient = PB_UP;
static int pbAx = 0, pbAy = 0;
static int pbCx[2] = {0, 0}, pbCy[2] = {0, 0};
static uint8_t pbActiveCube = 0;
static uint32_t pbMoves = 0;

static uint8_t pbState = PB_PLAY;
static uint32_t pbWinTimer = 0;
static uint8_t pbFragileTimer = 0, pbFragileCell = 255;
static uint32_t pbHintTimer = 0;

static float pbZoom = PB_ZOOM_NORMAL, pbZoomTarget = PB_ZOOM_NORMAL;
static float pbCamX = 0.0f, pbCamY = 0.0f;

// Pending move + original-style animation phases:
//   roll (first 90 deg around leading bottom edge, F += 0.075 / frame)
//   tip  (partial support only: second 90 deg around target centre-bottom,
//         F += 0.05*(1+nl*0.08) / frame)
//   fall (J: q.z -= 0.12*(1+nl*0.08), tumbling continues when not straight)
static bool pbRolling = false;
static uint32_t pbRollFrame = 0;
static PbVec3 pbRollStart[8];
static float pbRollPivot[3] = {0, 0, 0};
static int pbRollAxis = 1;         // 0 = world X, 1 = world Y
static float pbRollSign = 1.0f;
static uint8_t pbRollPiece = 0;    // 0 = full block, 1 = cube 0, 2 = cube 1

static bool pbNextSplit = false;
static uint8_t pbNextOrient = PB_UP;
static int pbNextAx = 0, pbNextAy = 0;
static int pbNextCx[2] = {0, 0}, pbNextCy[2] = {0, 0};
static uint8_t pbNextActive = 0;
static uint8_t pbNextSupport = PB_SUP_NORMAL;
static int pbNextPartialAxis = 1;
static float pbNextPartialSign = 1.0f;

// Static bbox / direction data for original eE() occluder-tile predicate.
static int pbAnimQx = 0, pbAnimQy = 0, pbAnimN2x = 0, pbAnimN2y = 0;
static int pbAnimOJ = 0, pbAnimOK = 0;
static bool pbAnimNG = false, pbAnimOG = false;

static bool pbTipping = false;
static float pbTipF = 0.05f, pbTipAngle = 0.0f;
static uint32_t pbTipNl = 0;
static int pbTipAxis = 1;
static float pbTipSign = 1.0f;
static float pbTipPivot[3] = {0, 0, 0};

static PbVec3 pbFallBase[8];
static float pbFallPivot[3] = {0, 0, 0};
static int pbFallAxis = 0;
static float pbFallSign = 1.0f;
static float pbFallNM = 0.0f, pbFallDrop = 0.0f;
static uint32_t pbFallNl = 0;
static uint8_t pbFallMode = PB_FALL_STRAIGHT;
static bool pbFallDone = false;
static uint32_t pbFallHold = 0;
static uint8_t pbFallPiece = 0;

static uint32_t pbFrameCount = 0, pbLastRenderUs = 0, pbLastPushUs = 0;
static uint32_t pbNextFrameUs = 0;

// Touch gesture state (logical 466x466 canvas; y grows downward).
static bool pbTouchDown = false;
static bool pbSwallowTouch = false;
static int pbTouchStartX = 0, pbTouchStartY = 0;
static int pbTouchLastX = 0, pbTouchLastY = 0;
static uint32_t pbTouchStartMs = 0;
static uint32_t pbTouchLastSeen = 0;
static uint8_t pbTouchMiss = 0;
static bool pbPendingTap = false;
static uint32_t pbPendingTapMs = 0;
static int pbLastTapX = 0, pbLastTapY = 0;
static uint32_t pbLastTapMs = 0;
static bool pbLastTapValid = false;

// Physical power key: double-click returns to the menu, long press opens the
// power-off dialog via powerConfirmLongPressTick() in the loop.
static bool sPbPwrPrev = false, sPbPwrTapPending = false;
static uint32_t sPbPwrDownAt = 0, sPbPwrTapAt = 0;

// ---------------------------------------------------------------------------
// Audio: original Picoblox 5512.5 Hz unsigned 8-bit PCM samples -> 48 kHz I2S
// ---------------------------------------------------------------------------
// Reuses the branch audio task (beepKickBasAudio -> branchAudioTask) and the
// shared I2S_NUM_0 / PA amplifier pins, mirroring the BAS / Pinball engines.
#define PB_AUD_SR 48000
#define PB_AUD_CHUNK 240           // 5 ms @ 48 kHz
#define PB_AUD_VOICES 4
#define PB_AUD_STEP 570654U        // round(48000 / 5512.5 * 65536)

struct PbAudVoice {
  bool active;
  const uint8_t *data;
  uint16_t len;
  uint32_t pos;
  uint32_t frac;
};

static PbAudVoice sPbAudVoices[PB_AUD_VOICES];
static uint8_t sPbAudNext = 0;
struct PbAudEvent { uint8_t id; };
static PbAudEvent sPbAudEvQ[16];
static volatile uint8_t sPbAudEvHead = 0, sPbAudEvTail = 0;
static volatile bool sPbAudWanted = false;
static volatile bool sPbAudRunning = false;
static volatile uint32_t sPbAudBlocks = 0, sPbAudPeak = 0, sPbAudErr = 0, sPbAudEvents = 0;

static void pbAudioPushEvent(uint8_t id) {
  if (id >= PB_SND_COUNT) return;
  portENTER_CRITICAL(&mux);
  const uint8_t nt = (uint8_t)((sPbAudEvTail + 1U) & 15U);
  if (nt != sPbAudEvHead) {
    sPbAudEvQ[sPbAudEvTail].id = id;
    sPbAudEvTail = nt;
  }
  portEXIT_CRITICAL(&mux);
}

static void pbPlaySfx(uint8_t id) {
  if (PB_SND_COUNT == 0) return;
  pbAudioPushEvent(id);
}

static void pbAudStartVoice(uint8_t id) {
  if (id >= PB_SND_COUNT) return;
  int slot = -1;
  for (int i = 0; i < PB_AUD_VOICES; i++) {
    if (!sPbAudVoices[i].active) { slot = i; break; }
  }
  if (slot < 0) {
    slot = (int)sPbAudNext;
    sPbAudNext = (uint8_t)((sPbAudNext + 1U) % PB_AUD_VOICES);
  }
  PbAudVoice &v = sPbAudVoices[slot];
  v.active = true;
  v.data = PB_SOUNDS[id].data;
  v.len = PB_SOUNDS[id].len;
  v.pos = 0;
  v.frac = 0;
}

static void pbAudDrainEvents() {
  for (;;) {
    uint8_t id = 255;
    portENTER_CRITICAL(&mux);
    if (sPbAudEvHead != sPbAudEvTail) {
      id = sPbAudEvQ[sPbAudEvHead].id;
      sPbAudEvHead = (uint8_t)((sPbAudEvHead + 1U) & 15U);
    }
    portEXIT_CRITICAL(&mux);
    if (id == 255) break;
    pbAudStartVoice(id);
    sPbAudEvents++;
  }
}

// Linear-interpolated upsample of one unsigned 8-bit voice, returns signed mix.
static inline int pbAudVoiceSample(PbAudVoice *v) {
  if (!v->active || !v->data || v->len < 2) { v->active = false; return 0; }
  const uint32_t p = v->pos;
  if (p >= v->len) { v->active = false; return 0; }
  const int a = (int)v->data[p];
  const int b = (p + 1U < v->len) ? (int)v->data[p + 1U] : a;
  const int s = a + (((b - a) * (int)(v->frac >> 8)) >> 8);
  uint32_t sum = v->frac + PB_AUD_STEP;
  v->pos = p + (sum >> 16);
  v->frac = sum & 0xFFFFU;
  if (v->pos >= v->len) v->active = false;
  return s - 128;
}

static void pbAudioRenderBlock(int16_t *stereo, int frames, float masterGain) {
  pbAudDrainEvents();
  for (int n = 0; n < frames; n++) {
    int mix = 0;
    for (int i = 0; i < PB_AUD_VOICES; i++) {
      if (sPbAudVoices[i].active) mix += pbAudVoiceSample(&sPbAudVoices[i]);
    }
    int v = (int)((float)mix * masterGain * 64.0f);
    if (v > 12000) v = 12000 + (v - 12000) / 4;
    else if (v < -12000) v = -12000 + (v + 12000) / 4;
    if (v > 16000) v = 16000; else if (v < -16000) v = -16000;
    if (speakerMuted) v = 0;
    const uint32_t av = (uint32_t)(v < 0 ? -v : v);
    if (av > sPbAudPeak) sPbAudPeak = av;
    stereo[2 * n] = (int16_t)v;
    stereo[2 * n + 1] = (int16_t)v;
  }
}

static void pbAudioServiceRun() {
  sPbAudRunning = true;
  i2s_chan_handle_t tx = nullptr;
  bool ready = false;
  while (sPbAudWanted) {
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    if (i2s_new_channel(&cc, &tx, nullptr) != ESP_OK) { tx = nullptr; delay(25); continue; }
    i2s_std_config_t sc = {};
    sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(PB_AUD_SR);
    sc.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    sc.gpio_cfg.mclk = (gpio_num_t)I2S_MCK_IO;
    sc.gpio_cfg.bclk = (gpio_num_t)I2S_BCK_IO;
    sc.gpio_cfg.ws   = (gpio_num_t)I2S_WS_IO;
    sc.gpio_cfg.dout = (gpio_num_t)I2S_DO_IO;
    sc.gpio_cfg.din  = I2S_GPIO_UNUSED;
    if (i2s_channel_init_std_mode(tx, &sc) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) {
      if (tx) { i2s_del_channel(tx); tx = nullptr; }
      delay(30);
      continue;
    }
    ready = true;
    break;
  }
  if (ready) {
    gpio_config_t paCfg = {};
    paCfg.pin_bit_mask = 1ULL << PA;
    paCfg.mode = GPIO_MODE_OUTPUT;
    paCfg.pull_up_en = GPIO_PULLUP_DISABLE;
    paCfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    paCfg.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&paCfg);
    gpio_set_level((gpio_num_t)PA, 1);
    delay(40);
    Serial.printf("[pbl] audio start 48k stereo (heap int=%u psram=%u)\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    static int16_t out[PB_AUD_CHUNK * 2];
    uint32_t blocks = 0;
    for (int bi = 0; bi < 2 && sPbAudWanted; bi++) {   // 10 ms fade-in
      pbAudioRenderBlock(out, PB_AUD_CHUNK, (float)(bi + 1) * 0.5f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sPbAudErr++;
      blocks++;
    }
    while (sPbAudWanted) {
      pbAudioRenderBlock(out, PB_AUD_CHUNK, 1.0f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sPbAudErr++;
      blocks++;
    }
    for (int bi = 0; bi < 3; bi++) {                    // 15 ms fade-out
      pbAudioRenderBlock(out, PB_AUD_CHUNK, 1.0f - (float)(bi + 1) / 3.0f);
      size_t done = 0;
      i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
      blocks++;
    }
    memset(out, 0, sizeof(out));
    size_t done = 0;
    i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
    delay(15);
    sPbAudBlocks = blocks;
    Serial.printf("[pbl] audio stop blocks=%u peak=%u err=%u ev=%u\n",
                  (unsigned)sPbAudBlocks, (unsigned)sPbAudPeak,
                  (unsigned)sPbAudErr, (unsigned)sPbAudEvents);
    gpio_set_level((gpio_num_t)PA, 0);
  }
  if (tx) {
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
    tx = nullptr;
  }
  sPbAudRunning = false;
}

static void pbAudioEngineStart() {
  uint32_t waitMs = 0;
  while (sPbAudRunning && waitMs < 120) { delay(1); waitMs++; }
  portENTER_CRITICAL(&mux);
  sPbAudEvHead = 0;
  sPbAudEvTail = 0;
  portEXIT_CRITICAL(&mux);
  memset(sPbAudVoices, 0, sizeof(sPbAudVoices));
  sPbAudNext = 0;
  sPbAudBlocks = 0;
  sPbAudPeak = 0;
  sPbAudErr = 0;
  sPbAudEvents = 0;
  sPbAudWanted = true;
  beepKickBasAudio();
}
static void pbAudioEngineStop() { sPbAudWanted = false; }
static bool pbAudioWanted() { return sPbAudWanted; }

static const uint16_t PB_COL_HUD = 0xFF9D;   // palette 7 (white)
static const uint16_t PB_COL_DIM = 0xC618;   // palette 6 (light grey)
static const uint16_t PB_COL_ACCENT = 0xFF64; // palette 10 (yellow)

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
static inline int pbClampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int pbMinI(int a, int b) { return a < b ? a : b; }
static inline int pbMaxI(int a, int b) { return a > b ? a : b; }
static inline float pbClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int pbHexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return 0;
}
static inline bool pbInBounds(int x, int y) { return x >= 0 && y >= 0 && x < pbW && y < pbH; }
static inline bool pbSolidAt(int x, int y) { return pbInBounds(x, y) && pbSolid[y * pbW + x] != 0; }
static inline bool pbSolidCell(int cell) { return cell >= 0 && cell < pbW * pbH && pbSolid[cell] != 0; }
static inline int pbCellOf(int x, int y) { return y * pbW + x; }

static void pbDrawBox(const PbVec3 corners[8]);
static void pbStartFall();

// ---------------------------------------------------------------------------
// Palette / framebuffer helpers
// ---------------------------------------------------------------------------
static inline void pbPx(int x, int y, uint16_t c) {
  if ((unsigned)x < PB_LW && (unsigned)y < PB_LH) pbFb[y * PB_LW + x] = c;
}

static void pbFillRect(int x0, int y0, int x1, int y1, uint16_t c) {
  x0 = pbMaxI(0, x0); y0 = pbMaxI(0, y0);
  x1 = pbMinI(PB_LW - 1, x1); y1 = pbMinI(PB_LH - 1, y1);
  if (x0 > x1 || y0 > y1) return;
  for (int y = y0; y <= y1; y++) {
    uint16_t *row = pbFb + y * PB_LW;
    for (int x = x0; x <= x1; x++) row[x] = c;
  }
}

// Draw a palette-index sprite (0xFF = transparent) with nearest scaling.
static void pbDrawSprite(const uint8_t *spr, int sw, int sh, int dx, int dy, int dw, int dh) {
  if (dw <= 0 || dh <= 0) return;
  if (dx >= PB_LW || dy >= PB_LH || dx + dw <= 0 || dy + dh <= 0) return;
  for (int y = 0; y < dh; y++) {
    const int py = dy + y;
    if ((unsigned)py >= PB_LH) continue;
    const int sy = (y * sh) / dh;
    const uint8_t *srow = spr + sy * sw;
    uint16_t *drow = pbFb + py * PB_LW;
    for (int x = 0; x < dw; x++) {
      const int px = dx + x;
      if ((unsigned)px >= PB_LW) continue;
      const uint8_t p = srow[(x * sw) / dw];
      if (p != 0xFF) drow[px] = PB_PAL32_RGB565[p & 31];
    }
  }
}

// Horizontally mirrored palette-index sprite (round-split selection marker).
static void pbDrawSpriteFlipX(const uint8_t *spr, int sw, int sh, int dx, int dy, int dw, int dh) {
  if (dw <= 0 || dh <= 0) return;
  if (dx >= PB_LW || dy >= PB_LH || dx + dw <= 0 || dy + dh <= 0) return;
  for (int y = 0; y < dh; y++) {
    const int py = dy + y;
    if ((unsigned)py >= PB_LH) continue;
    const int sy = (y * sh) / dh;
    const uint8_t *srow = spr + sy * sw;
    uint16_t *drow = pbFb + py * PB_LW;
    for (int x = 0; x < dw; x++) {
      const int px = dx + x;
      if ((unsigned)px >= PB_LW) continue;
      const int sx = sw - 1 - ((x * sw) / dw);
      const uint8_t p = srow[sx];
      if (p != 0xFF) drow[px] = PB_PAL32_RGB565[p & 31];
    }
  }
}

static void pbDrawText(const char *s, int x, int y, uint16_t c, int scale) {
  if (!s || scale <= 0) return;
  int cx = x;
  for (const char *p = s; *p; p++, cx += 4 * scale) {
    int ch = (unsigned char)*p;
    if (ch < 32 || ch > 127) continue;
    const uint8_t *g = PB_FONT[ch - 32];
    for (int row = 0; row < 8; row++) {
      const uint8_t bits = g[row];
      if (!bits) continue;
      for (int col = 0; col < 8; col++) {
        if (!((bits >> col) & 1)) continue;
        if (scale == 1) pbPx(cx + col, y + row, c);
        else pbFillRect(cx + col * scale, y + row * scale, cx + (col + 1) * scale - 1, y + (row + 1) * scale - 1, c);
      }
    }
  }
}

static int pbTextWidth(const char *s, int scale) {
  int n = s ? (int)strlen(s) : 0;
  return n > 0 ? n * 4 * scale - scale : 0;
}

static void pbDrawTextShadow(const char *s, int x, int y, uint16_t c, int scale) {
  pbDrawText(s, x + 1, y + 1, PB_PAL32_RGB565[0], scale);
  pbDrawText(s, x, y, c, scale);
}

// ---------------------------------------------------------------------------
// Level setup
// ---------------------------------------------------------------------------
static void pbSaveStage(uint8_t stage) {
  Preferences pr;
  if (pr.begin("roundgames", false)) {
    pr.putInt("pb_stage", (int)stage);
    pr.end();
  }
}

static uint8_t pbLoadSavedStage() {
  Preferences pr;
  int v = 1;
  if (pr.begin("roundgames", true)) {
    v = pr.getInt("pb_stage", 1);
    pr.end();
  }
  return (uint8_t)pbClampI(v, 1, PB_STAGE_COUNT);
}

static void pbResetTouchState() {
  pbTouchDown = false;
  pbTouchMiss = 0;
  pbSwallowTouch = true;
  pbPendingTap = false;
  pbLastTapValid = false;
}

static void pbLoadStage(uint8_t stage) {
  pbStageNum = (uint8_t)pbClampI(stage, 1, PB_STAGE_COUNT);
  pbStage = &PB_STAGES[pbStageNum - 1];
  pbW = pbStage->w;
  pbH = pbStage->h;
  const int cells = pbW * pbH;
  memset(pbTile, 0, sizeof(pbTile));
  memset(pbSolid, 0, sizeof(pbSolid));
  pbStartX = 0; pbStartY = 1;
  for (int i = 0; i < cells && i < PB_MAX_CELLS; i++) {
    const uint8_t v = (uint8_t)pbHexVal(pbStage->map[i]);
    pbTile[i] = v;
    pbSolid[i] = (v > 0 && v != 12) ? 1 : 0;
    if (v == 1) { pbStartX = (uint8_t)(i % pbW); pbStartY = (uint8_t)(i / pbW); }
  }
  // Bridges: closed/open according to the stage's initial bridge flag.
  for (int gi = 0; gi < pbStage->groupCount; gi++) {
    const PbBridgeGroup &g = PB_GROUPS[pbStage->groupOffset + gi];
    for (int bj = 0; bj < g.bridgeCount; bj++) {
      const int cell = PB_BRIDGES[g.bridgeOffset + bj];
      if (cell >= 0 && cell < cells) pbSolid[cell] = pbStage->initialOpen ? 1 : 0;
    }
  }
  for (int i = 0; i < pbStage->preOpenCount; i++) {
    const int cell = PB_PREOPEN[pbStage->preOpenOffset + i];
    if (cell >= 0 && cell < cells) pbSolid[cell] = 1;
  }

  pbSplit = false;
  pbOrient = PB_UP;
  pbAx = pbStartX; pbAy = pbStartY;
  pbCx[0] = pbCx[1] = pbAx; pbCy[0] = pbCy[1] = pbAy;
  pbActiveCube = 0;
  pbMoves = 0;
  pbState = PB_PLAY;
  pbWinTimer = 0;
  pbFragileTimer = 0;
  pbFragileCell = 255;
  pbHintTimer = 0;
  pbRolling = false;
  pbRollFrame = 0;
  pbTipping = false;
  pbTipF = 0.05f; pbTipAngle = 0.0f; pbTipNl = 0;
  pbFallMode = PB_FALL_STRAIGHT;
  pbFallDone = false; pbFallHold = 0;
  pbFallNM = 0.0f; pbFallDrop = 0.0f; pbFallNl = 0; pbFallPiece = 0;
  pbNextSupport = PB_SUP_NORMAL;
  pbNextPartialAxis = 1; pbNextPartialSign = 1.0f;
  pbAnimQx = pbAnimQy = pbAnimN2x = pbAnimN2y = 0;
  pbAnimOJ = pbAnimOK = 0; pbAnimNG = false; pbAnimOG = false;
  pbCamX = (float)pbAx; pbCamY = (float)pbAy;
  pbNextFrameUs = micros();
  pbResetTouchState();
}

// ---------------------------------------------------------------------------
// Pose helpers
// ---------------------------------------------------------------------------
static void pbPiecePose(bool split, uint8_t orient, int ax, int ay, int cx, int cy,
                        PbVec3 &center, PbVec3 &half) {
  if (split) {
    center = {(float)cx, (float)cy, 0.5f};
    half = {0.5f, 0.5f, 0.5f};
  } else if (orient == PB_UP) {
    center = {(float)ax, (float)ay, 1.0f};
    half = {0.5f, 0.5f, 1.0f};
  } else if (orient == PB_X) {
    center = {(float)ax + 0.5f, (float)ay, 0.5f};
    half = {1.0f, 0.5f, 0.5f};
  } else {
    center = {(float)ax, (float)ay + 0.5f, 0.5f};
    half = {0.5f, 1.0f, 0.5f};
  }
}

static void pbCornersFromPose(bool split, uint8_t orient, int ax, int ay, int cx, int cy, PbVec3 out[8]) {
  PbVec3 c, h;
  pbPiecePose(split, orient, ax, ay, cx, cy, c, h);
  // Corner order matches the PICO-8 original: -x,+x alternating around each z face
  // starting at the back corner, so the face index tables below stay outward-wound.
  for (int i = 0; i < 8; i++) {
    const int q = i & 3;
    out[i].x = c.x + ((q == 1 || q == 2) ? h.x : -h.x);
    out[i].y = c.y + ((q == 2 || q == 3) ? h.y : -h.y);
    out[i].z = c.z + ((i >= 4) ? h.z : -h.z);
  }
}

static void pbCurrentFullCorners(PbVec3 out[8]) {
  pbCornersFromPose(false, pbOrient, pbAx, pbAy, 0, 0, out);
}

static void pbCubeCorners(int idx, PbVec3 out[8]) {
  pbCornersFromPose(true, PB_UP, 0, 0, pbCx[idx], pbCy[idx], out);
}

static void pbRotateAboutAxis(PbVec3 in[8], const float pivot[3], int axis, float ang, PbVec3 out[8]) {
  const float s = sinf(ang), c = cosf(ang);
  for (int i = 0; i < 8; i++) {
    float x = in[i].x - pivot[0];
    float y = in[i].y - pivot[1];
    float z = in[i].z - pivot[2];
    if (axis == 0) { // X axis
      const float ny = y * c - z * s;
      const float nz = y * s + z * c;
      y = ny; z = nz;
    } else {         // Y axis
      const float nx = x * c + z * s;
      const float nz = -x * s + z * c;
      x = nx; z = nz;
    }
    out[i].x = x + pivot[0];
    out[i].y = y + pivot[1];
    out[i].z = z + pivot[2];
  }
}

// ---------------------------------------------------------------------------
// Projection and 3D box rendering
// ---------------------------------------------------------------------------
// PICO-8 original projection: tiles/block pivot around screen (63,56) at 1x
// (camera at cell K,L; world z=0 is the tile surface, +z rises 16px per unit).
static inline void pbProject(float wx, float wy, float wz, float &sx, float &sy) {
  const float z = pbZoom;
  const float dx = wx - pbCamX;
  const float dy = wy - pbCamY;
  sx = 48.0f + 15.0f * z + (dx - dy) * 16.0f * z;
  sy = 48.0f + 8.0f * z + (dx + dy) * 8.0f * z - wz * PB_Z_UNIT * z;
}

static inline void pbTileOrigin(float col, float row, float &sx, float &sy) {
  const float z = pbZoom;
  const float dx = col - pbCamX;
  const float dy = row - pbCamY;
  sx = 48.0f + (dx - dy) * 16.0f * z;
  sy = 48.0f + (dx + dy) * 8.0f * z;
}

// Fill a convex quad in screen space.
static void pbFillQuad(float px[4], float py[4], uint16_t color) {
  float minX = px[0], maxX = px[0], minY = py[0], maxY = py[0];
  for (int i = 1; i < 4; i++) {
    if (px[i] < minX) minX = px[i];
    if (px[i] > maxX) maxX = px[i];
    if (py[i] < minY) minY = py[i];
    if (py[i] > maxY) maxY = py[i];
  }
  int x0 = (int)floorf(minX); int x1 = (int)ceilf(maxX);
  int y0 = (int)floorf(minY); int y1 = (int)ceilf(maxY);
  x0 = pbMaxI(x0, 0); y0 = pbMaxI(y0, 0);
  x1 = pbMinI(x1, PB_LW - 1); y1 = pbMinI(y1, PB_LH - 1);
  if (x0 > x1 || y0 > y1) return;
  float area = 0.0f;
  for (int i = 0; i < 4; i++) {
    const int j = (i + 1) & 3;
    area += px[i] * py[j] - px[j] * py[i];
  }
  if (fabsf(area) < 0.01f) return;
  const float sign = area > 0.0f ? 1.0f : -1.0f;
  for (int y = y0; y <= y1; y++) {
    const float fy = (float)y + 0.5f;
    for (int x = x0; x <= x1; x++) {
      const float fx = (float)x + 0.5f;
      bool inside = true;
      for (int i = 0; i < 4; i++) {
        const int j = (i + 1) & 3;
        const float cross = (px[j] - px[i]) * (fy - py[i]) - (py[j] - py[i]) * (fx - px[i]);
        if (cross * sign < -0.02f) { inside = false; break; }
      }
      if (inside) pbPx(x, y, color);
    }
  }
}

static void pbDrawBox(const PbVec3 corners[8]) {
  static const uint8_t faces[6][4] = {
    {0, 3, 2, 1}, // z-
    {4, 5, 6, 7}, // z+
    {0, 1, 5, 4}, // y-
    {2, 3, 7, 6}, // y+
    {0, 4, 7, 3}, // x-
    {1, 2, 6, 5}, // x+
  };
  // Original Picoblox face shading: oj = {13,12,11} after its screen palette
  // remap becomes {8,24,2}; lighting vector ol = (.2018,.8071,.5549).
  static const uint16_t shades[3] = {
    PB_PAL32_RGB565[8], PB_PAL32_RGB565[24], PB_PAL32_RGB565[2]
  };
  float sx[8], sy[8];
  for (int i = 0; i < 8; i++) pbProject(corners[i].x, corners[i].y, corners[i].z, sx[i], sy[i]);
  struct PFace { int idx; float depth; float px[4], py[4]; uint16_t color; };
  PFace vis[6];
  int nv = 0;
  for (int fi = 0; fi < 6; fi++) {
    const uint8_t *f = faces[fi];
    const PbVec3 &a = corners[f[0]];
    const PbVec3 &b = corners[f[1]];
    const PbVec3 &c = corners[f[2]];
    const PbVec3 &d = corners[f[3]];
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    const float nx = uy * vz - uz * vy;
    const float ny = uz * vx - ux * vz;
    const float nz = ux * vy - uy * vx;
    const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
    if (nl < 1e-6f) continue;
    const float nnx = nx / nl, nny = ny / nl, nnz = nz / nl;
    // Orthographic camera looks from (+,+,+) along (1,1,1).
    if (nnx + nny + nnz <= 0.02f) continue;
    const float q = pbClampF(nnx * 0.2018f + nny * 0.8071f + nnz * 0.5549f, 0.0f, 1.0f);
    int shade = (int)floorf((1.0f - q) * 3.0f) + 1;
    shade = pbClampI(shade, 1, 3);
    PFace &vf = vis[nv++];
    vf.idx = fi;
    vf.depth = (a.x + b.x + c.x + d.x + a.y + b.y + c.y + d.y + a.z + b.z + c.z + d.z) * 0.25f;
    vf.color = shades[shade - 1];
    for (int k = 0; k < 4; k++) {
      vf.px[k] = sx[f[k]];
      vf.py[k] = sy[f[k]];
    }
  }
  // Paint far faces first.
  for (int i = 1; i < nv; i++) {
    PFace key = vis[i];
    int j = i - 1;
    while (j >= 0 && vis[j].depth > key.depth) { vis[j + 1] = vis[j]; j--; }
    vis[j + 1] = key;
  }
  for (int i = 0; i < nv; i++) pbFillQuad(vis[i].px, vis[i].py, vis[i].color);
}

// ---------------------------------------------------------------------------
// Camera / view
// ---------------------------------------------------------------------------
static inline void pbPoseCenter(bool split, uint8_t orient, int ax, int ay, int cx, int cy,
                                float &tx, float &ty) {
  if (split) {
    tx = (float)cx; ty = (float)cy;
  } else if (orient == PB_UP) {
    tx = (float)ax; ty = (float)ay;
  } else if (orient == PB_X) {
    tx = (float)ax + 0.5f; ty = (float)ay;
  } else {
    tx = (float)ax; ty = (float)ay + 0.5f;
  }
}

static void pbCameraTarget(float &tx, float &ty) {
  if (pbRolling) {
    if (pbNextSplit) pbPoseCenter(true, PB_UP, 0, 0, pbNextCx[pbNextActive], pbNextCy[pbNextActive], tx, ty);
    else pbPoseCenter(false, pbNextOrient, pbNextAx, pbNextAy, 0, 0, tx, ty);
  } else if (pbSplit) {
    pbPoseCenter(true, PB_UP, 0, 0, pbCx[pbActiveCube], pbCy[pbActiveCube], tx, ty);
  } else {
    pbPoseCenter(false, pbOrient, pbAx, pbAy, 0, 0, tx, ty);
  }
}

static void pbStepCamera() {
  float tx, ty;
  pbCameraTarget(tx, ty);
  const float k = 0.11f;
  pbCamX += (tx - pbCamX) * k;
  pbCamY += (ty - pbCamY) * k;
  if (fabsf(tx - pbCamX) < 0.01f) pbCamX = tx;
  if (fabsf(ty - pbCamY) < 0.01f) pbCamY = ty;
  // Original O toggles 1x / 0.5x instantly; snapping keeps pixels crisp.
  pbZoom = pbZoomTarget;
}

// ---------------------------------------------------------------------------
// Gameplay helpers
// ---------------------------------------------------------------------------
static bool pbAllOccupiedSupported() {
  if (pbSplit) return pbSolidAt(pbCx[0], pbCy[0]) && pbSolidAt(pbCx[1], pbCy[1]);
  if (pbOrient == PB_UP) return pbSolidAt(pbAx, pbAy);
  if (pbOrient == PB_X) return pbSolidAt(pbAx, pbAy) && pbSolidAt(pbAx + 1, pbAy);
  return pbSolidAt(pbAx, pbAy) && pbSolidAt(pbAx, pbAy + 1);
}

// Straight drop (original oW: N=true -> no rotation, q.z -= .12*(1+nl*.08)).
// Used when a fragile tile vanishes or a bridge disappears under a cube.
static void pbStartFall() {
  if (pbState == PB_FALL || pbFallDone) return;
  pbRolling = false;
  pbTipping = false;
  pbFallMode = PB_FALL_STRAIGHT;
  pbFallNM = 0.0f;
  pbFallDrop = 0.0f;
  pbFallNl = 0;
  pbFallDone = false;
  pbFallHold = 0;
  pbFallAxis = 0;
  pbFallSign = 0.0f;
  pbFallPivot[0] = pbFallPivot[1] = pbFallPivot[2] = 0.0f;
  if (pbSplit) {
    pbFallPiece = (uint8_t)(pbActiveCube + 1);
    pbCubeCorners(pbActiveCube, pbFallBase);
  } else {
    pbFallPiece = 0;
    pbCurrentFullCorners(pbFallBase);
  }
  pbState = PB_FALL;
}

static void pbZeroFallMotion() {
  pbRolling = false;
  pbTipping = false;
  pbFallMode = PB_FALL_TUMBLE;
  pbFallNM = 1.0f;       // starts at 90 degrees after first roll / tip
  pbFallDrop = 0.0f;
  pbFallNl = 0;
  pbFallDone = false;
  pbFallHold = 0;
}

static uint32_t pbHollowSeed = 1;
static void pbPlayHollow() {
  pbHollowSeed = pbHollowSeed * 1664525u + 1013904223u;
  pbPlaySfx((uint8_t)(PB_SND_HOLLOW + ((pbHollowSeed >> 16) % 3U)));
}

// Returns bit0 if any bridge opened, bit1 if any bridge closed.
static int pbSetRangeSolid(const PbBridgeGroup &g, int start, int end, int mode) {
  if (start >= end) return 0;
  bool d = false;
  if (mode == 1) d = true;
  else if (mode == 0) {
    const int first = PB_BRIDGES[g.bridgeOffset + start];
    d = !pbSolidCell(first);
  }
  int change = 0;
  for (int i = start; i < end; i++) {
    const int cell = PB_BRIDGES[g.bridgeOffset + i];
    if (cell < 0 || cell >= pbW * pbH) continue;
    const uint8_t before = pbSolid[cell];
    const uint8_t after = (mode == 3) ? (before ? 0 : 1) : (d ? 1 : 0);
    if (after != before) {
      pbSolid[cell] = after;
      change |= after ? 1 : 2;
    }
  }
  return change;
}

static int pbFindGroup(int cell) {
  if (!pbStage) return -1;
  for (int i = 0; i < pbStage->groupCount; i++) {
    if ((int)PB_GROUPS[pbStage->groupOffset + i].swCell == cell) return i;
  }
  return -1;
}

// Toggle the bridge range(s) controlled by the switch on `cell`.
// Returns bit0 if any bridge opened, bit1 if any bridge closed.
static int pbApplySwitchCell(int cell) {
  const int gi = pbFindGroup(cell);
  if (gi < 0) return 0;
  const PbBridgeGroup &g = PB_GROUPS[pbStage->groupOffset + gi];
  if (g.swType == 3) return 0; // split tiles have no bridge group
  // First segment [0..cut), then remaining [cut..count).
  int cut = g.cut;
  if (cut > g.bridgeCount) cut = g.bridgeCount;
  return pbSetRangeSolid(g, 0, cut, g.mode1) |
         pbSetRangeSolid(g, cut, g.bridgeCount, g.mode2);
}

static bool pbExplicitSplit(int cell, int &t1, int &t2) {
  if (!pbStage) return false;
  for (int i = 0; i < pbStage->splitCount; i++) {
    const PbSplit &s = PB_SPLITS[pbStage->splitOffset + i];
    if ((int)s.cell == cell) { t1 = s.t1; t2 = s.t2; return true; }
  }
  return false;
}

static void pbDoSplit(int cell) {
  int t1 = -1, t2 = -1;
  if (!pbExplicitSplit(cell, t1, t2)) {
    if (pbStage->tile7Count >= 1) t1 = PB_TILE7[pbStage->tile7Offset];
    if (pbStage->tile7Count >= 2) t2 = PB_TILE7[pbStage->tile7Offset + 1];
    if (t1 < 0) t1 = cell;
    if (t2 < 0) t2 = pbStartY * pbW + pbStartX;
  }
  pbSplit = true;
  pbCx[0] = t1 % pbW; pbCy[0] = t1 / pbW;
  pbCx[1] = t2 % pbW; pbCy[1] = t2 / pbW;
  pbActiveCube = 0;
  pbHintTimer = PB_HINT_FRAMES;
  pbRolling = false;
  pbPlaySfx(PB_SND_SPLIT);
  // After teleporting, the active cube follows the camera.
  float tx, ty;
  pbCameraTarget(tx, ty);
  pbCamX = tx; pbCamY = ty;
}

static void pbToggleCube() {
  if (!gPbActive || !pbSplit || pbRolling || pbTipping || pbState != PB_PLAY) return;
  pbActiveCube ^= 1;
  pbHintTimer = PB_HINT_FRAMES;
}

static void pbAfterLand() {
  if (pbState != PB_PLAY) return;
  if (pbSplit) {
    // Two cubes rejoin when they end up orthogonally adjacent (original e7 merge).
    if (abs(pbCx[0] - pbCx[1]) + abs(pbCy[0] - pbCy[1]) == 1) {
      if (pbCx[0] != pbCx[1]) {
        pbOrient = PB_X;
        pbAx = pbMinI(pbCx[0], pbCx[1]);
        pbAy = pbCy[0];
      } else {
        pbOrient = PB_Y;
        pbAx = pbCx[0];
        pbAy = pbMinI(pbCy[0], pbCy[1]);
      }
      pbSplit = false;
      pbActiveCube = 0;
      pbPlaySfx(PB_SND_JOIN);
    }
  }

  if (pbSplit) {
    // A split cube can only press soft switches, never heavy switches / the exit / split tiles.
    const int cell = pbCy[pbActiveCube] * pbW + pbCx[pbActiveCube];
    if (!pbSolidCell(cell)) { pbStartFall(); return; }
    const int t = pbTile[cell];
    if (t != 13) {
      if (t == 2) pbPlayHollow();
      else if (t == 4) pbPlaySfx(PB_SND_HALFMETAL);
      else pbPlaySfx(PB_SND_HALF);
    }
    if (t == 10) {
      const int ch = pbApplySwitchCell(cell);
      if (ch & 1) pbPlaySfx(PB_SND_BOPEN);
      else if (ch & 2) pbPlaySfx(PB_SND_BCLOSE);
      else pbPlaySfx(PB_SND_SMALLSW);
      const int oi = 1 - pbActiveCube;
      if (!pbSolidCell(pbCy[oi] * pbW + pbCx[oi])) {
        // The other cube lost its bridge: it falls, so make it the falling cube.
        pbActiveCube ^= 1;
        pbHintTimer = PB_HINT_FRAMES;
        pbStartFall();
      }
    }
    return;
  }

  const bool upright = (pbOrient == PB_UP);
  const bool inA = pbInBounds(pbAx, pbAy);
  const int aCell = inA ? (pbAy * pbW + pbAx) : -1;
  int bx = pbAx, by = pbAy;
  if (pbOrient == PB_X) bx = pbAx + 1;
  else if (pbOrient == PB_Y) by = pbAy + 1;
  const bool inB = pbInBounds(bx, by);
  const int bCell = inB ? (by * pbW + bx) : -1;
  if (!pbSolidCell(aCell) || !pbSolidCell(bCell)) { pbStartFall(); return; }

  const int aTile = pbTile[aCell];
  const int bTile = (bCell != aCell) ? pbTile[bCell] : 0;
  const bool splitTrigger = upright && aTile == 3;
  const bool exitPrimary = aTile == 13;
  const bool fragileTrigger = upright && aTile == 2;

  // Landing sounds follow the original e7 branch order: exit/split tiles are
  // silent, fragile tiles get hollow/fragile, bridges metal, else clonk/half.
  if (!exitPrimary && !splitTrigger) {
    if (!fragileTrigger && (aTile == 2 || bTile == 2)) pbPlayHollow();
    else if (aTile == 4 || bTile == 4) pbPlaySfx(PB_SND_METAL);
    else if (!fragileTrigger) pbPlaySfx(PB_SND_CLONK);
  }

  // Soft switches trigger from either occupied cell; heavy switches only from
  // the primary cell of an upright full block. Toggling a bridge underneath
  // the full block does not drop it immediately (matches original e7/oS).
  if (aTile == 10 || (aTile == 11 && upright)) {
    const int ch = pbApplySwitchCell(aCell);
    if (ch & 1) pbPlaySfx(PB_SND_BOPEN);
    else if (ch & 2) pbPlaySfx(PB_SND_BCLOSE);
    else pbPlaySfx(aTile == 11 ? PB_SND_BIGSW : PB_SND_SMALLSW);
  }
  if (bTile == 10) {
    const int ch = pbApplySwitchCell(bCell);
    if (ch & 1) pbPlaySfx(PB_SND_BOPEN);
    else if (ch & 2) pbPlaySfx(PB_SND_BCLOSE);
    else pbPlaySfx(PB_SND_SMALLSW);
  }

  if (upright && aTile == 13) {
    pbState = PB_WIN;
    pbWinTimer = PB_WIN_FRAMES;
    pbPlaySfx(PB_SND_WIN);
    if (pbStageNum >= PB_STAGE_COUNT) pbSaveStage(PB_STAGE_COUNT);
    return;
  }
  if (upright && aTile == 3) {
    pbDoSplit(aCell);
    return;
  }
  if (upright && aTile == 2) {
    pbFragileTimer = PB_FRAGILE_FRAMES;
    pbFragileCell = (uint8_t)aCell;
    pbPlaySfx(PB_SND_FRAGILE);
  }
}

static void pbApplyPendingMove() {
  pbSplit = pbNextSplit;
  pbOrient = pbNextOrient;
  pbAx = pbNextAx; pbAy = pbNextAy;
  pbCx[0] = pbNextCx[0]; pbCy[0] = pbNextCy[0];
  pbCx[1] = pbNextCx[1]; pbCy[1] = pbNextCy[1];
  pbActiveCube = pbNextActive;
  pbRolling = false;
  pbAfterLand();
}

// Original roll interpolation: input frame is F=.075 but no=G (drawn static);
// each following update adds .075 and sets no=nf(S,F*.25*O); completion at
// 13 updates. pbRollFrame counts updates after the input frame.
static float pbRollAngleFrac() {
  if (pbRollFrame == 0) return 0.0f;
  float f = PB_ROLL_STEP * (float)(pbRollFrame + 1);
  return f > 1.0f ? 1.0f : f;
}

// First 90-degree roll finished (original es() F>=1 branch).
static void pbFinishRoll() {
  pbRolling = false;
  if (pbNextSupport == PB_SUP_NORMAL) {
    pbApplyPendingMove();
    return;
  }
  if (pbNextSupport == PB_SUP_VOID) {
    // Void move: original leaves orientation/anchor/centre untouched; J starts
    // at the 90-degree roll pose around the original leading edge pivot.
    memcpy(pbFallBase, pbRollStart, sizeof(pbFallBase));
    pbFallPivot[0] = pbRollPivot[0]; pbFallPivot[1] = pbRollPivot[1]; pbFallPivot[2] = pbRollPivot[2];
    pbFallAxis = pbRollAxis;
    pbFallSign = pbRollSign;
    pbFallPiece = pbRollPiece;
    pbZeroFallMotion();
    pbState = PB_FALL;
    return;
  }
  // Partial support: original moves logical pose to the target anchor and then
  // enters the second 90-degree tip (nm) around the target pose bottom-centre.
  pbSplit = pbNextSplit;
  pbOrient = pbNextOrient;
  pbAx = pbNextAx; pbAy = pbNextAy;
  pbCx[0] = pbNextCx[0]; pbCy[0] = pbNextCy[0];
  pbCx[1] = pbNextCx[1]; pbCy[1] = pbNextCy[1];
  pbActiveCube = pbNextActive;
  PbVec3 center, half;
  if (pbSplit) pbPiecePose(true, PB_UP, 0, 0, pbCx[pbActiveCube], pbCy[pbActiveCube], center, half);
  else pbPiecePose(false, pbOrient, pbAx, pbAy, 0, 0, center, half);
  pbTipPivot[0] = center.x;
  pbTipPivot[1] = center.y;
  pbTipPivot[2] = center.z - half.z;   // ground plane under target centre
  pbTipAxis = pbNextPartialAxis;
  pbTipSign = pbNextPartialSign;
  pbTipF = PB_TIP_STEP;
  pbTipAngle = 0.0f;
  pbTipNl = 0;
  pbTipping = true;
}

// Compute the next pose for a direction and classify its support like the
// original e6/e3 (normal / partial / void). Off-grid destinations classify as
// void/partial and are animated as a real edge fall rather than a slide.
static bool pbComputeMove(int dx, int dy) {
  if (dx == 0 && dy == 0) return false;
  if (pbSplit) {
    const int idx = pbActiveCube;
    const int nx = pbCx[idx] + dx;
    const int ny = pbCy[idx] + dy;
    const int oi = 1 - idx;
    if (nx == pbCx[oi] && ny == pbCy[oi]) return false;
    pbNextSplit = true;
    pbNextOrient = PB_UP;
    pbNextAx = pbAx; pbNextAy = pbAy;
    pbNextCx[0] = pbCx[0]; pbNextCy[0] = pbCy[0];
    pbNextCx[1] = pbCx[1]; pbNextCy[1] = pbCy[1];
    pbNextCx[idx] = nx; pbNextCy[idx] = ny;
    pbNextActive = pbActiveCube;
    pbNextSupport = pbSolidAt(nx, ny) ? PB_SUP_NORMAL : PB_SUP_VOID;
    pbNextPartialAxis = 1; pbNextPartialSign = 1.0f;
    pbAnimQx = pbAnimN2x = nx; pbAnimQy = pbAnimN2y = ny;
    pbAnimNG = false; pbAnimOG = false;
    pbAnimOJ = nx; pbAnimOK = ny;
    return true;
  }
  pbNextSplit = false;
  pbNextOrient = pbOrient;
  pbNextAx = pbAx; pbNextAy = pbAy;
  pbNextCx[0] = pbCx[0]; pbNextCy[0] = pbCy[0];
  pbNextCx[1] = pbCx[1]; pbNextCy[1] = pbCy[1];
  pbNextActive = 0;

  int nx = pbAx, ny = pbAy;
  uint8_t no = pbOrient;
  if (pbOrient == PB_UP) {
    if (dx < 0) { no = PB_X; nx = pbAx - 2; }
    else if (dx > 0) { no = PB_X; nx = pbAx + 1; }
    else if (dy < 0) { no = PB_Y; ny = pbAy - 2; }
    else if (dy > 0) { no = PB_Y; ny = pbAy + 1; }
  } else if (pbOrient == PB_X) {
    if (dx < 0) { no = PB_UP; nx = pbAx - 1; }
    else if (dx > 0) { no = PB_UP; nx = pbAx + 2; }
    else if (dy < 0) { ny = pbAy - 1; }
    else if (dy > 0) { ny = pbAy + 1; }
  } else {
    if (dy < 0) { no = PB_UP; ny = pbAy - 1; }
    else if (dy > 0) { no = PB_UP; ny = pbAy + 2; }
    else if (dx < 0) { nx = pbAx - 1; }
    else if (dx > 0) { nx = pbAx + 1; }
  }
  pbNextOrient = no; pbNextAx = nx; pbNextAy = ny;

  const bool nG = (no != PB_UP);
  int n2x = nx, n2y = ny;
  if (nG) {
    if (no == PB_X) n2x = nx + 1;
    else n2y = ny + 1;
  }
  const bool supQ = pbSolidAt(nx, ny);
  const bool sup2 = nG ? pbSolidAt(n2x, n2y) : supQ;
  uint8_t cls;
  if (!nG) cls = supQ ? PB_SUP_NORMAL : PB_SUP_VOID;
  else if (supQ && sup2) cls = PB_SUP_NORMAL;
  else if (supQ || sup2) cls = PB_SUP_PARTIAL;
  else cls = PB_SUP_VOID;
  pbNextSupport = cls;
  pbAnimQx = nx; pbAnimQy = ny;
  pbAnimN2x = n2x; pbAnimN2y = n2y;
  pbAnimNG = nG;
  pbAnimOG = false;
  pbAnimOJ = nx; pbAnimOK = ny;
  pbNextPartialAxis = 1; pbNextPartialSign = 1.0f;
  if (cls == PB_SUP_PARTIAL) {
    const int o = supQ ? 1 : -1;
    const int vx = (n2x - nx) * o;
    const int vy = (n2y - ny) * o;
    // Original oE(vx,vy): world-Y rotation (axis 2 => our index 1) when vx!=0,
    // world-X rotation (axis 1 => our index 0) otherwise.
    if (vx != 0) { pbNextPartialAxis = 1; pbNextPartialSign = vx > 0 ? 1.0f : -1.0f; }
    else { pbNextPartialAxis = 0; pbNextPartialSign = vy > 0 ? -1.0f : 1.0f; }
    pbAnimOG = (vx < 0 || vy < 0);
    pbAnimOJ = supQ ? n2x : nx;
    pbAnimOK = supQ ? n2y : ny;
  }
  return true;
}

static void pbDoMove(int dx, int dy) {
  if (!gPbActive || pbRolling || pbTipping || pbState != PB_PLAY || pbFragileTimer > 0) return;
  if (dx == 0 && dy == 0) return;
  if (!pbComputeMove(dx, dy)) return;
  pbMoves++;
  pbRolling = true;
  pbRollFrame = 0;
  pbRollPiece = pbSplit ? (uint8_t)(pbActiveCube + 1) : 0;

  PbVec3 center, half;
  if (pbSplit) pbPiecePose(true, PB_UP, 0, 0, pbCx[pbActiveCube], pbCy[pbActiveCube], center, half);
  else pbPiecePose(false, pbOrient, pbAx, pbAy, 0, 0, center, half);
  if (pbSplit) pbCubeCorners(pbActiveCube, pbRollStart);
  else pbCurrentFullCorners(pbRollStart);

  // Original e6: halfAlong = (dx!=0 ? hx : hy); n0 = (dx*halfAlong, dy*halfAlong, -hz).
  const float halfAlong = dx != 0 ? half.x : half.y;
  pbRollPivot[0] = center.x + (float)dx * halfAlong;
  pbRollPivot[1] = center.y + (float)dy * halfAlong;
  pbRollPivot[2] = center.z - half.z;   // ground plane
  pbRollAxis = dx != 0 ? 1 : 0;
  pbRollSign = dx != 0 ? (dx > 0 ? 1.0f : -1.0f) : (dy > 0 ? -1.0f : 1.0f);
  pbState = PB_PLAY;
}

static void pbStep() {
  pbStepCamera();
  if (pbHintTimer > 0) pbHintTimer--;

  if (pbRolling) {
    pbRollFrame++;
    if (pbRollFrame >= PB_ROLL_STEPS) pbFinishRoll();
    return;
  }
  if (pbTipping) {
    // Original nm phase: F += .05*(1+nl*.08), nl += 1.
    const float step = PB_TIP_STEP * (1.0f + (float)pbTipNl * PB_FALL_ACCEL_STEP);
    pbTipNl++;
    pbTipF += step;
    if (pbTipF >= 0.999f) {
      pbTipF = 1.0f;
      pbTipAngle = 1.0f;
      pbTipping = false;
      // Target pose becomes the base pose for the tumbling J fall around the
      // tip pivot (bottom-centre of target) with initial angle 90 degrees.
      pbCurrentFullCorners(pbFallBase);
      pbFallPivot[0] = pbTipPivot[0]; pbFallPivot[1] = pbTipPivot[1]; pbFallPivot[2] = pbTipPivot[2];
      pbFallAxis = pbTipAxis;
      pbFallSign = pbTipSign;
      pbFallPiece = 0;
      pbZeroFallMotion();
      pbFallNl = pbTipNl;
      pbState = PB_FALL;
    } else {
      pbTipAngle = pbTipF;
    }
    return;
  }
  if (pbFragileTimer > 0) {
    if (--pbFragileTimer == 0) {
      if (pbFragileCell < PB_MAX_CELLS) pbSolid[pbFragileCell] = 0;
      pbStartFall();
    }
    return;
  }
  if (pbState == PB_FALL) {
    if (pbFallDone) {
      if (pbFallHold > 0) pbFallHold--;
      if (pbFallHold == 0) pbLoadStage(pbStageNum);
      return;
    }
    // Original J branch: o=1+nl*.08; nM+=.05*o; q.z-=.12*o; nl+=1.
    const float o = 1.0f + (float)pbFallNl * PB_FALL_ACCEL_STEP;
    pbFallNM += PB_FALL_SPEED_STEP * o;
    pbFallDrop += PB_FALL_GRAVITY * o;
    pbFallNl++;
    if (pbFallNl >= PB_FALL_END_NL) {
      pbPlaySfx(PB_SND_LOSE);
      pbFallDone = true;
      pbFallHold = PB_LOSE_HOLD_FRAMES;
    }
    return;
  }
  if (pbState == PB_WIN) {
    if (pbWinTimer > 0) pbWinTimer--;
    if (pbWinTimer == 0) {
      if (pbStageNum < PB_STAGE_COUNT) {
        const uint8_t next = (uint8_t)(pbStageNum + 1);
        pbLoadStage(next);
        pbSaveStage(next);
      } else {
        pbState = PB_CLEAR;
      }
    }
    return;
  }
  if (pbState == PB_CLEAR) return;

  // Delayed single tap = X key (switch the active split cube). The delay is
  // longer than the double-tap window so a zoom double-tap never sends X.
  if (pbPendingTap && (uint32_t)(millis() - pbPendingTapMs) > PB_SINGLE_TAP_MS) {
    pbPendingTap = false;
    if (pbSplit) {
      pbActiveCube ^= 1;
      pbHintTimer = PB_HINT_FRAMES;
      Serial.printf("[pbl] tap -> active cube=%u\n", (unsigned)pbActiveCube);
    }
  }
}

// ---------------------------------------------------------------------------
// Touch input: diagonal swipe mapping + double tap zoom
// ---------------------------------------------------------------------------
static void pbHandleTap(int x, int y, uint32_t now) {
  if (pbLastTapValid && (uint32_t)(now - pbLastTapMs) <= PB_DOUBLE_TAP_MS &&
      abs(x - pbLastTapX) <= 90 && abs(y - pbLastTapY) <= 90) {
    pbLastTapValid = false;
    pbPendingTap = false;
    pbZoomTarget = (pbZoomTarget > 0.75f) ? PB_ZOOM_OUT : PB_ZOOM_NORMAL;
    Serial.printf("[pbl] double tap -> zoom=%s\n", pbZoomTarget > 0.75f ? "normal" : "out");
    return;
  }
  pbLastTapValid = true;
  pbLastTapMs = now;
  pbLastTapX = x; pbLastTapY = y;
  pbPendingTap = true;
  pbPendingTapMs = now;
}

static void pbProcessSwipe(int dx, int dy, int x, int y, uint32_t now) {
  (void)x; (void)y;
  const int adx = abs(dx), ady = abs(dy);
  const int dist2 = dx * dx + dy * dy;
  const int minDist2 = 16 * 16; // logical 466 canvas: generous ~12px physical swipe
  if (dist2 < minDist2) {
    if (abs(dx) <= 14 && abs(dy) <= 14) pbHandleTap(x, y, now);
    return;
  }
  pbPendingTap = false;
  pbLastTapValid = false;
  // Give generous margin: map the swipe quadrant to the four PICO-8 directions.
  // NW(-x,-y)=LEFT, NE(+x,-y)=UP, SE(+x,+y)=RIGHT, SW(-x,+y)=DOWN.
  int sdx = (dx > 0) ? 1 : (dx < 0 ? -1 : 0);
  int sdy = (dy > 0) ? 1 : (dy < 0 ? -1 : 0);
  // Nearly horizontal / vertical swipes snap to the intuitive diagonal.
  if (adx * 4 < ady && sdx == 0) sdx = (sdy < 0) ? 1 : -1;
  if (ady * 4 < adx && sdy == 0) sdy = (sdx < 0) ? -1 : 1;
  if (adx < 4 && sdx == 0) sdx = (sdy < 0) ? 1 : -1;
  if (ady < 4 && sdy == 0) sdy = (sdx < 0) ? -1 : 1;
  if (adx * 5 < ady) { // mostly vertical: up -> NE, down -> SW
    sdx = (sdy < 0) ? 1 : -1;
  } else if (ady * 5 < adx) { // mostly horizontal: left -> NW, right -> SE
    sdy = (sdx < 0) ? -1 : 1;
  }
  int mdx = 0, mdy = 0;
  if (sdx < 0 && sdy < 0) mdx = -1;        // NW -> left
  else if (sdx > 0 && sdy < 0) mdy = -1;   // NE -> up
  else if (sdx > 0 && sdy > 0) mdx = 1;    // SE -> right
  else if (sdx < 0 && sdy > 0) mdy = 1;    // SW -> down
  if (mdx != 0 || mdy != 0) {
    Serial.printf("[pbl] swipe d=(%d,%d) -> %s\n", dx, dy,
                  mdx < 0 ? "LEFT" : mdx > 0 ? "RIGHT" : mdy < 0 ? "UP" : "DOWN");
    if (pbState == PB_CLEAR) return;
    pbDoMove(mdx, mdy);
  }
}

static void pbTouchPoll(uint32_t now) {
  static uint32_t lastPoll = 0;
  if (now - lastPoll < 8UL) return;
  lastPoll = now;
  if (!touchOK) return;
  if (pbSwallowTouch || touchSwallowUntilRelease) {
    int16_t sx[2] = {0}, sy[2] = {0};
    touchIrq = false;
    if (touch.getPoint(sx, sy, 1) == 0) {
      pbSwallowTouch = false;
      touchSwallowUntilRelease = false;
    }
    return;
  }
  int16_t x[2] = {0}, y[2] = {0};
  touchIrq = false;
  const uint8_t n = touch.getPoint(x, y, 1);
  if (n > 0) {
    panelPointToLogical(x[0], y[0]);
    lastUserAt = now;
    pbTouchLastSeen = now;
    pbTouchMiss = 0;
    if (!pbTouchDown) {
      pbTouchDown = true;
      pbPendingTap = false; // a new gesture cancels a pending single-tap X
      pbTouchStartX = x[0]; pbTouchStartY = y[0];
      pbTouchLastX = x[0]; pbTouchLastY = y[0];
      pbTouchStartMs = now;
    } else {
      pbTouchLastX = x[0]; pbTouchLastY = y[0];
    }
  } else if (pbTouchDown) {
    if (++pbTouchMiss >= 3 && now - pbTouchLastSeen >= 25UL) {
      pbTouchMiss = 0;
      pbTouchDown = false;
      const int dx = pbTouchLastX - pbTouchStartX;
      const int dy = pbTouchLastY - pbTouchStartY;
      const uint32_t dur = now - pbTouchStartMs;
      if (pbState == PB_CLEAR) {
        // Tap on the completion screen restarts from stage 1.
        if (abs(dx) <= 14 && abs(dy) <= 14 && dur <= 600) {
          pbLoadStage(1);
          pbSaveStage(1);
          Serial.println("[pbl] restart stage 1");
        }
        return;
      }
      pbProcessSwipe(dx, dy, pbTouchStartX, pbTouchStartY, now);
    }
  } else {
    // idle: let pending single tap timeout happen in pbStep
  }
}

// Debug touch injection in logical 466x466 canvas coordinates.
void picobloxDebugTouch(int x, int y, int down) {
  const uint32_t now = millis();
  if (down) {
    pbTouchDown = true;
    pbPendingTap = false;
    pbTouchStartX = x; pbTouchStartY = y;
    pbTouchLastX = x; pbTouchLastY = y;
    pbTouchStartMs = now;
    pbTouchLastSeen = now;
    pbTouchMiss = 0;
  } else if (pbTouchDown) {
    pbTouchDown = false;
    const int dx = pbTouchLastX - pbTouchStartX;
    const int dy = pbTouchLastY - pbTouchStartY;
    const uint32_t dur = now - pbTouchStartMs;
    if (pbState == PB_CLEAR) {
      if (abs(dx) <= 14 && abs(dy) <= 14 && dur <= 600) { pbLoadStage(1); pbSaveStage(1); }
      return;
    }
    pbProcessSwipe(dx, dy, pbTouchStartX, pbTouchStartY, now);
  }
}

void picobloxDebugSwipe(int dx, int dy) {
  // Simulate a clean swipe gesture then release it.
  const uint32_t now = millis();
  if (dx == 0 && dy == 0) return;
  pbTouchStartX = 200; pbTouchStartY = 200;
  pbTouchLastX = 200 + dx; pbTouchLastY = 200 + dy;
  pbTouchStartMs = now;
  pbProcessSwipe(dx, dy, 200, 200, now);
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------
// Closed bridges are drawn sunken by 10 px before the solid tile pass
// (original eg(): spr 56,0 at tile Y + 10*j when E[cell] is false).
static void pbRenderClosedBridges() {
  const float z = pbZoom;
  const int dw = pbMaxI(1, (int)floorf(32.0f * z + 0.5f));
  const int dh = pbMaxI(1, (int)floorf(25.0f * z + 0.5f));
  for (int sum = 0; sum <= pbW + pbH - 2; sum++) {
    const int r0 = pbMaxI(0, sum - (pbW - 1));
    const int r1 = pbMinI(pbH - 1, sum);
    for (int row = r0; row <= r1; row++) {
      const int col = sum - row;
      const int cell = row * pbW + col;
      if (pbTile[cell] != 4 || pbSolid[cell]) continue;
      float sx, sy;
      pbTileOrigin((float)col, (float)row, sx, sy);
      pbDrawSprite(PB_SPR_BRIDGE, PB_SPR_W, PB_SPR_H,
                   (int)floorf(sx), (int)floorf(sy + 10.0f * z), dw, dh);
    }
  }
}

static void pbDrawTileCell(int col, int row) {
  const int cell = row * pbW + col;
  const int tile = pbTile[cell];
  if (tile == 0 || tile == 12) return;
  if (tile == 2 && !pbSolid[cell]) return;
  if (tile == 4 && !pbSolid[cell]) return; // already drawn sunken
  const float z = pbZoom;
  const int dw = pbMaxI(1, (int)floorf(32.0f * z + 0.5f));
  const int dh = pbMaxI(1, (int)floorf(25.0f * z + 0.5f));
  float sx, sy;
  pbTileOrigin((float)col, (float)row, sx, sy);
  if (tile == 13) {
    const int hw = pbMaxI(1, (int)floorf(13.0f * z + 0.5f));
    const int hh = pbMaxI(1, (int)floorf(7.0f * z + 0.5f));
    pbDrawSprite(PB_SPR_HOLE, PB_SPR_HOLE_W, PB_SPR_HOLE_H,
                 (int)floorf(sx + 10.0f * z), (int)floorf(sy + 8.0f * z), hw, hh);
    return;
  }
  const uint8_t *spr = PB_SPR_NORMAL;
  if (tile == 4) spr = PB_SPR_BRIDGE;
  else if (tile == 2) spr = PB_SPR_FRAGILE;
  else if (tile == 10) spr = PB_SPR_SWITCH_SOFT;
  else if (tile == 11) spr = PB_SPR_SWITCH_HEAVY;
  else if (tile == 3) spr = PB_SPR_SWITCH_SPLIT;
  pbDrawSprite(spr, PB_SPR_W, PB_SPR_H, (int)floorf(sx), (int)floorf(sy), dw, dh);
}

static void pbRenderBoard() {
  pbRenderClosedBridges();
  // Solid tiles / hole markers in back-to-front diagonal order.
  for (int sum = 0; sum <= pbW + pbH - 2; sum++) {
    const int r0 = pbMaxI(0, sum - (pbW - 1));
    const int r1 = pbMinI(pbH - 1, sum);
    for (int row = r0; row <= r1; row++) pbDrawTileCell(sum - row, row);
  }
}

static float pbWinDrop() {
  const uint32_t elapsed = (pbWinTimer < PB_WIN_FRAMES) ? (PB_WIN_FRAMES - pbWinTimer) : 0;
  if (elapsed <= PB_WIN_PAUSE_FRAMES) return 0.0f;
  float drop = (float)(elapsed - PB_WIN_PAUSE_FRAMES) * PB_WIN_SINK_STEP;
  if (drop > PB_WIN_SINK_MAX) drop = PB_WIN_SINK_MAX;
  return drop;
}

// ---- original shadow (nz/i[]/u): lit faces projected to ground with nY=(-.5,.5,.7071),
// then existing raw palette pixels are remapped 9->8,5->1,2->7,6->4,15->1,14->1.
static inline uint16_t pbShadowColor(uint16_t c) {
  if (c == PB_PAL32_RGB565[28]) return PB_PAL32_RGB565[1];   // raw 9 -> 8
  if (c == PB_PAL32_RGB565[6]) return PB_PAL32_RGB565[5];    // raw 5 -> 1
  if (c == PB_PAL32_RGB565[3]) return PB_PAL32_RGB565[19];   // raw 2 -> 7
  if (c == PB_PAL32_RGB565[7]) return PB_PAL32_RGB565[13];   // raw 6 -> 4
  if (c == PB_PAL32_RGB565[15] || c == PB_PAL32_RGB565[31]) return PB_PAL32_RGB565[5]; // raw 15/14 -> 1
  return c;
}

static void pbFillShadowQuad(float px[4], float py[4]) {
  float minX = px[0], maxX = px[0], minY = py[0], maxY = py[0];
  for (int i = 1; i < 4; i++) {
    if (px[i] < minX) minX = px[i];
    if (px[i] > maxX) maxX = px[i];
    if (py[i] < minY) minY = py[i];
    if (py[i] > maxY) maxY = py[i];
  }
  int x0 = (int)floorf(minX); int x1 = (int)ceilf(maxX);
  int y0 = (int)floorf(minY); int y1 = (int)ceilf(maxY);
  x0 = pbMaxI(x0, 0); y0 = pbMaxI(y0, 0);
  x1 = pbMinI(x1, PB_LW - 1); y1 = pbMinI(y1, PB_LH - 1);
  if (x0 > x1 || y0 > y1) return;
  float area = 0.0f;
  for (int i = 0; i < 4; i++) {
    const int j = (i + 1) & 3;
    area += px[i] * py[j] - px[j] * py[i];
  }
  if (fabsf(area) < 0.01f) return;
  const float sign = area > 0.0f ? 1.0f : -1.0f;
  for (int y = y0; y <= y1; y++) {
    const float fy = (float)y + 0.5f;
    for (int x = x0; x <= x1; x++) {
      const float fx = (float)x + 0.5f;
      bool inside = true;
      for (int i = 0; i < 4; i++) {
        const int j = (i + 1) & 3;
        const float cross = (px[j] - px[i]) * (fy - py[i]) - (py[j] - py[i]) * (fx - px[i]);
        if (cross * sign < -0.02f) { inside = false; break; }
      }
      if (inside) {
        uint16_t &p = pbFb[y * PB_LW + x];
        p = pbShadowColor(p);
      }
    }
  }
}

static void pbDrawShadow(const PbVec3 corners[8]) {
  static const uint8_t faces[6][4] = {
    {0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
    {2, 3, 7, 6}, {0, 4, 7, 3}, {1, 2, 6, 5},
  };
  const float lx = -0.5f, ly = 0.5f, lz = 0.70710678f;
  for (int fi = 0; fi < 6; fi++) {
    const uint8_t *f = faces[fi];
    const PbVec3 &a = corners[f[0]];
    const PbVec3 &b = corners[f[1]];
    const PbVec3 &c = corners[f[2]];
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    const float nx = uy * vz - uz * vy;
    const float ny = uz * vx - ux * vz;
    const float nz = ux * vy - uy * vx;
    const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
    if (nl < 1e-6f) continue;
    if ((nx * lx + ny * ly + nz * lz) / nl <= 0.0f) continue; // face lit toward nY
    float px[4], py[4];
    for (int k = 0; k < 4; k++) {
      const PbVec3 &p = corners[f[k]];
      const float e = p.z > 0.0f ? (p.z / lz) : 0.0f;
      pbProject(p.x + 0.5f * e, p.y - 0.5f * e, 0.0f, px[k], py[k]);
    }
    pbFillShadowQuad(px, py);
  }
}

static float pbFallCenterZ() {
  float z = 0.0f;
  for (int i = 0; i < 8; i++) z += pbFallBase[i].z;
  return z * 0.125f - pbFallDrop;
}

// Original win render (nB/on): while sinking into the exit slot, block
// corners below the platform plane (z=0) are clamped onto that plane so the
// block can never draw through the platform underside; once the top reaches
// the floor (q.z + halfZ <= ground) it is no longer drawn.
static bool pbWinningCorners(PbVec3 c[8]) {
  const float drop = pbWinDrop();
  const float topZ = 2.0f - drop;             // upright long block: base 0, top 2
  if (topZ <= 0.0f) return false;
  pbCurrentFullCorners(c);
  for (int i = 0; i < 8; i++) {
    c[i].z -= drop;
    if (c[i].z < 0.0f) c[i].z = 0.0f;
  }
  return true;
}

static void pbDrawWinningBlock() {
  PbVec3 c[8];
  if (!pbWinningCorners(c)) return;
  pbDrawBox(c);
}

static void pbComputeRollCorners(PbVec3 out[8]) {
  const float ang = pbRollSign * PB_HALF_PI * pbRollAngleFrac();
  pbRotateAboutAxis(pbRollStart, pbRollPivot, pbRollAxis, ang, out);
}

static void pbComputeTipCorners(PbVec3 out[8]) {
  PbVec3 base[8];
  pbCurrentFullCorners(base);
  const float ang = pbTipSign * PB_HALF_PI * pbTipAngle;
  pbRotateAboutAxis(base, pbTipPivot, pbTipAxis, ang, out);
}

static void pbComputeFallCorners(PbVec3 out[8]) {
  if (pbFallMode == PB_FALL_TUMBLE) {
    const float ang = pbFallSign * PB_HALF_PI * pbFallNM;
    PbVec3 rot[8];
    pbRotateAboutAxis(pbFallBase, pbFallPivot, pbFallAxis, ang, rot);
    memcpy(out, rot, sizeof(rot));
  } else {
    memcpy(out, pbFallBase, sizeof(pbFallBase));
  }
  for (int i = 0; i < 8; i++) out[i].z -= pbFallDrop;
}

static void pbDrawFallingInserted() {
  PbVec3 c[8];
  pbComputeFallCorners(c);
  pbDrawBox(c);
}

// Cell whose tile depth is used to insert the block into the painter pass
// (original _draw: f = (n1 or nN) and H(A,B) or -1; block drawn from on()).
static void pbBlockDepthCell(int &col, int &row) {
  if (pbState == PB_WIN) {
    col = pbAx; row = pbAy;
  } else if (pbSplit && pbFallPiece >= 1 && pbFallPiece <= 2) {
    const int idx = (int)(pbFallPiece - 1);
    col = pbCx[idx]; row = pbCy[idx];
  } else {
    col = pbAx; row = pbAy;
  }
}

// Primary tiles are painted back-to-front; the winning / straight-falling
// block is painted at its cell's depth so every platform tile in front of it
// is painted afterwards and correctly occludes it.
static void pbRenderBoardDepthSortedWithBlock() {
  pbRenderClosedBridges();
  int fcol = 0, frow = 0;
  pbBlockDepthCell(fcol, frow);
  const int fsum = fcol + frow;
  bool blockDrawn = false;
  for (int sum = 0; sum <= pbW + pbH - 2; sum++) {
    const int c0 = pbMaxI(0, sum - (pbH - 1));
    const int c1 = pbMinI(pbW - 1, sum);
    for (int col = c0; col <= c1; col++) {
      if (!blockDrawn && (sum > fsum || (sum == fsum && col > fcol))) {
        if (pbState == PB_WIN) pbDrawWinningBlock(); else pbDrawFallingInserted();
        blockDrawn = true;
      }
      pbDrawTileCell(col, sum - col);
      if (!blockDrawn && sum == fsum && col == fcol) {
        if (pbState == PB_WIN) pbDrawWinningBlock(); else pbDrawFallingInserted();
        blockDrawn = true;
      }
    }
  }
  if (!blockDrawn) {
    if (pbState == PB_WIN) pbDrawWinningBlock(); else pbDrawFallingInserted();
  }
}

// Original eE() occluder-tile predicate for tumbling/tipping falls: tiles it
// returns true for are deferred until after the block is drawn so platform
// foreground tiles cover the block passing behind/below them.
static bool pbTileIsOccluder(int col, int row) {
  if (!(pbTipping || (pbState == PB_FALL && pbFallMode == PB_FALL_TUMBLE))) return false;
  int axis; float sign; float F; bool isJ;
  if (pbTipping) {
    axis = pbTipAxis; sign = pbTipSign; F = pbTipF; isJ = false;
  } else {
    axis = pbFallAxis; sign = pbFallSign; F = 0.0f; isJ = true;
  }
  int e = pbMinI(pbAnimQx, pbAnimN2x);
  int l = pbMinI(pbAnimQy, pbAnimN2y);
  int d = pbMaxI(pbAnimQx, pbAnimN2x);
  int a = pbMaxI(pbAnimQy, pbAnimN2y);
  if (pbAnimOG && (isJ || F > 0.5f)) {
    e = d = pbAnimOJ;
    l = a = pbAnimOK;
  }
  const float fdir = (axis == 1) ? sign : 0.0f;       // original f = S==2 and O or 0
  const float tdir = (axis == 0) ? -sign : 0.0f;      // original t = S==1 and -O or 0
  if (col >= e && row >= l) return col > d || row > a;
  return (fdir < 0.0f && col == e - 1 && row > a) ||
         (tdir < 0.0f && row == l - 1 && col > d);
}

static void pbRenderPlayBlocks() {
  if (pbRolling) {
    PbVec3 anim[8];
    pbComputeRollCorners(anim);
    if (pbSplit) {
      const int act = pbActiveCube, oth = 1 - act;
      PbVec3 oc[8];
      pbCubeCorners(oth, oc);
      pbDrawShadow(oc);
      pbDrawShadow(anim);
      const bool actBehind = (pbCx[act] + pbCy[act]) <= (pbCx[oth] + pbCy[oth]);
      if (actBehind) { pbDrawBox(anim); pbDrawBox(oc); }
      else { pbDrawBox(oc); pbDrawBox(anim); }
    } else {
      pbDrawShadow(anim);
      pbDrawBox(anim);
    }
    return;
  }
  if (pbSplit) {
    PbVec3 c0[8], c1[8];
    pbCubeCorners(0, c0);
    pbCubeCorners(1, c1);
    pbDrawShadow(c0);
    pbDrawShadow(c1);
    const int act = pbActiveCube, oth = 1 - act;
    const bool actBehind = (pbCx[act] + pbCy[act]) <= (pbCx[oth] + pbCy[oth]);
    if (act == 0) {
      if (actBehind) { pbDrawBox(c0); pbDrawBox(c1); } else { pbDrawBox(c1); pbDrawBox(c0); }
    } else {
      if (actBehind) { pbDrawBox(c1); pbDrawBox(c0); } else { pbDrawBox(c0); pbDrawBox(c1); }
    }
    return;
  }
  PbVec3 c[8];
  pbCurrentFullCorners(c);
  pbDrawShadow(c);
  pbDrawBox(c);
}

// Tipping (nm) and tumbling fall (J with nN=false): non-deferred tiles first,
// then shadow + animated block(s), then the original eE() occluder tiles.
static void pbRenderAnimatedOccluded() {
  static uint8_t defCol[PB_MAX_CELLS], defRow[PB_MAX_CELLS];
  int ndef = 0;
  pbRenderClosedBridges();
  for (int sum = 0; sum <= pbW + pbH - 2; sum++) {
    const int r0 = pbMaxI(0, sum - (pbW - 1));
    const int r1 = pbMinI(pbH - 1, sum);
    for (int row = r0; row <= r1; row++) {
      const int col = sum - row;
      if (ndef < PB_MAX_CELLS && pbTileIsOccluder(col, row)) {
        defCol[ndef] = (uint8_t)col;
        defRow[ndef] = (uint8_t)row;
        ndef++;
      } else {
        pbDrawTileCell(col, row);
      }
    }
  }
  if (pbTipping) {
    PbVec3 anim[8];
    pbComputeTipCorners(anim);
    pbDrawShadow(anim);
    pbDrawBox(anim);
  } else {
    PbVec3 anim[8];
    pbComputeFallCorners(anim);
    const float cz = pbFallCenterZ();
    if (pbSplit && pbFallPiece >= 1 && pbFallPiece <= 2) {
      const int fi = (int)(pbFallPiece - 1);
      const int oi = 1 - fi;
      PbVec3 oc[8];
      pbCubeCorners(oi, oc);
      pbDrawShadow(oc);
      if (cz > 0.0f) pbDrawShadow(anim);
      const bool activeBehind = (pbCx[fi] + pbCy[fi]) <= (pbCx[oi] + pbCy[oi]);
      if (activeBehind) { pbDrawBox(anim); pbDrawBox(oc); }
      else { pbDrawBox(oc); pbDrawBox(anim); }
    } else {
      if (cz > 0.0f) pbDrawShadow(anim);
      pbDrawBox(anim);
    }
  }
  for (int i = 0; i < ndef; i++) pbDrawTileCell((int)defCol[i], (int)defRow[i]);
  // Original eG(): when split occluders exist, inactive cube is redrawn last.
  if (!pbTipping && pbSplit && pbFallPiece >= 1 && pbFallPiece <= 2) {
    PbVec3 oc[8];
    pbCubeCorners(1 - (int)(pbFallPiece - 1), oc);
    pbDrawBox(oc);
  }
}

// Win / straight-fall depth-inserted path: block painted at its cell's depth
// inside the tile pass, then original nz() shadow applied over the frame.
static void pbRenderDepthInsertedState() {
  pbRenderBoardDepthSortedWithBlock();
  PbVec3 anim[8];
  if (pbState == PB_WIN) {
    if (pbWinningCorners(anim)) pbDrawShadow(anim);
    return;
  }
  pbComputeFallCorners(anim);
  if (pbFallCenterZ() > 0.0f) pbDrawShadow(anim);
  if (pbSplit && pbFallPiece >= 1 && pbFallPiece <= 2) {
    PbVec3 oc[8];
    pbCubeCorners(1 - (int)(pbFallPiece - 1), oc);
    pbDrawShadow(oc);
    pbDrawBox(oc);
  }
}

// Original eD(): side markers flanking the active split cube after a switch.
static void pbRenderSplitMarkers() {
  if (!pbSplit || pbState != PB_PLAY || pbTipping || pbHintTimer == 0) return;
  const float z = pbZoom;
  float mx, my;
  pbProject((float)pbCx[pbActiveCube], (float)pbCy[pbActiveCube], 0.5f, mx, my);
  const int mw = pbMaxI(1, (int)floorf(7.0f * z + 0.5f));
  const int mh = pbMaxI(1, (int)floorf(25.0f * z + 0.5f));
  const int ly = (int)floorf(my - 13.0f * z);
  pbDrawSprite(PB_SPR_MARKER, PB_SPR_MARKER_W, PB_SPR_MARKER_H,
               (int)floorf(mx - 23.0f * z), ly, mw, mh);
  pbDrawSpriteFlipX(PB_SPR_MARKER, PB_SPR_MARKER_W, PB_SPR_MARKER_H,
                    (int)floorf(mx + 18.0f * z), ly, mw, mh);
}

static void pbRenderHud() {
  char buf[40];
  if (pbState == PB_CLEAR) {
    const uint16_t bg = PB_PAL32_RGB565[17];
    pbFillRect(0, 0, PB_LW - 1, PB_LH - 1, bg);
    const char *t1 = "PICOBLOX";
    const char *t2 = "all 33 stages cleared!";
    const char *t3 = "tap to restart";
    const int x1 = 64 - pbTextWidth(t1, 2) / 2;
    pbDrawText(t1, x1 + 1, 29, PB_PAL32_RGB565[0], 2);
    pbDrawText(t1, x1, 28, PB_COL_ACCENT, 2);
    pbDrawText(t2, 64 - pbTextWidth(t2, 1) / 2, 56, PB_COL_HUD, 1);
    pbDrawText(t3, 64 - pbTextWidth(t3, 1) / 2, 98, PB_COL_DIM, 1);
    return;
  }
  snprintf(buf, sizeof(buf), "stage %02u/%02u", (unsigned)pbStageNum, (unsigned)PB_STAGE_COUNT);
  pbDrawTextShadow(buf, 64 - pbTextWidth(buf, 1) / 2, 9, PB_COL_HUD, 1);
  snprintf(buf, sizeof(buf), "moves: %06lu", (unsigned long)pbMoves);
  pbDrawTextShadow(buf, 64 - pbTextWidth(buf, 1) / 2, 109, PB_COL_HUD, 1);

  if (pbSplit && pbState == PB_PLAY && !pbTipping) {
    const char *t = "tap: switch cube";
    pbDrawTextShadow(t, 64 - pbTextWidth(t, 1) / 2, 99, PB_COL_DIM, 1);
  }
  if (pbState == PB_WIN) {
    const uint32_t elapsed = (pbWinTimer < PB_WIN_FRAMES) ? (PB_WIN_FRAMES - pbWinTimer) : 0;
    if (elapsed >= 56) {
      const char *t = "stage clear!";
      const int x = 64 - pbTextWidth(t, 2) / 2;
      pbDrawTextShadow(t, x, 42, PB_COL_ACCENT, 2);
    }
  }
}

static void pbRender() {
  if (pbState == PB_CLEAR) {
    pbRenderHud();
    return;
  }
  const int n = PB_LW * PB_LH;
  const uint16_t bg = PB_PAL32_RGB565[17];
  for (int i = 0; i < n; i++) pbFb[i] = bg;
  if (pbState == PB_WIN || (pbState == PB_FALL && pbFallMode == PB_FALL_STRAIGHT)) {
    pbRenderDepthInsertedState();
  } else if (pbTipping || (pbState == PB_FALL && pbFallMode == PB_FALL_TUMBLE)) {
    pbRenderAnimatedOccluded();
  } else {
    pbRenderBoard();
    pbRenderPlayBlocks();
  }
  pbRenderSplitMarkers();
  pbRenderHud();
}

// 128x128 -> 3x scale, center crop 4 logical px each side -> 360x360 streamed rows.
static void pbStreamFillRow(uint16_t *dstSwapped, int py, int w, void *ctx) {
  (void)ctx;
  int ly = PB_LOG_CROP + py / PB_SCALE;
  if (ly >= PB_LH) ly = PB_LH - 1;
  const uint16_t *src = pbFb + (size_t)ly * PB_LW + PB_LOG_CROP;
  int di = 0;
  for (int i = 0; i < 120 && di < w; i++) {
    const uint16_t v = src[i];
    const uint16_t s = (uint16_t)((v >> 8) | (v << 8));
    for (int k = 0; k < PB_SCALE && di < w; k++) dstSwapped[di++] = s;
  }
  while (di < w) dstSwapped[di++] = 0;
}

static void pbPresent() {
  if (!pbFb) return;
  const uint32_t t0 = micros();
  fastPushStreamRows(0, 0, PB_VIEW, PB_VIEW, pbStreamFillRow, nullptr);
  pbLastRenderUs = 0;
  pbLastPushUs = micros() - t0;
  pbFrameCount++;
}

// ---------------------------------------------------------------------------
// Physical power key: double-click exits to the menu
// ---------------------------------------------------------------------------
static bool pbPowerTapEvent(uint32_t now) {
  if (sPbPwrTapPending && (uint32_t)(now - sPbPwrTapAt) <= 450UL) {
    sPbPwrTapPending = false;
    return true;
  }
  sPbPwrTapPending = true;
  sPbPwrTapAt = now;
  return false;
}

static void pbPowerPoll() {
#ifdef BOARD_ROUND_DISPLAY
  const uint32_t now = millis();
  const bool down = digitalRead(BOARD_POWER_KEY_PIN) == LOW;
  if (down && !sPbPwrPrev) sPbPwrDownAt = now;
  if (!down && sPbPwrPrev) {
    const uint32_t dur = now - sPbPwrDownAt;
    if (dur >= KEY_TAP_MIN_MS && dur <= 600UL) {
      if (pbPowerTapEvent(now)) {
        Serial.println("[pbl] power double-click -> exit");
        sPbPwrPrev = false;
        picobloxExit();
        return;
      }
    } else if (dur > 600UL) {
      sPbPwrTapPending = false;
    }
  }
  if (sPbPwrTapPending && (uint32_t)(now - sPbPwrTapAt) > 450UL) sPbPwrTapPending = false;
  sPbPwrPrev = down;
#endif
}

// ---------------------------------------------------------------------------
// Lifecycle / public API
// ---------------------------------------------------------------------------
bool picobloxActive() { return gPbActive; }
const uint16_t *picobloxViewPtr() { return pbViewMem; }

void picobloxStart() {
  if (gPbActive) return;
  if (page != 0 || !onWaitScreen || inNav || cruiseOn || sliding || fxOn || callOn || pairOn) {
    Serial.printf("[pbl] start ignored (not on standby) page=%d wait=%d nav=%d cruise=%d slide=%d fx=%d call=%d pair=%d\n",
                  page, (int)onWaitScreen, (int)inNav, (int)cruiseOn, (int)sliding, (int)fxOn, (int)callOn, (int)pairOn);
    return;
  }
  if (uiLocked) { Serial.println("[pbl] start ignored (locked)"); return; }
  gPbActive = true;
  gPbNeedInit = true;
  pbResetTouchState();
  sPbPwrPrev = false; sPbPwrTapPending = false; sPbPwrDownAt = 0; sPbPwrTapAt = 0;
  lastUserAt = millis();
  bgmRequestStop();
  Serial.printf("[pbl] start requested (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

static void pbInitOnce() {
  if (pbFb) { free(pbFb); pbFb = nullptr; }
  if (pbViewMem) { free(pbViewMem); pbViewMem = nullptr; }
  pbFb = (uint16_t *)ps_malloc((size_t)PB_LW * PB_LH * sizeof(uint16_t));
  if (!pbFb) pbFb = (uint16_t *)heap_caps_malloc((size_t)PB_LW * PB_LH * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!pbFb) {
    Serial.printf("[pbl] alloc failed heap_int=%u psram=%u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    gPbActive = false; gPbNeedInit = false;
    drawWaiting(bleConnected ? WAIT_READY : WAIT_NOLINK);
    return;
  }
  pbZoom = PB_ZOOM_NORMAL;
  pbZoomTarget = PB_ZOOM_NORMAL;
  pbLoadStage(pbLoadSavedStage());
  pbAudioEngineStart();
  boardBrightness(brightnessForcedValue() > 0 ? brightnessForcedValue() : userBrightness);
  pbFrameCount = 0; pbLastRenderUs = 0; pbLastPushUs = 0;
  pbNextFrameUs = micros();
  pbRender();
  Serial.printf("[pbl] init ok stage=%u grid=%ux%u fb=%p heap int=%u psram=%u\n",
                (unsigned)pbStageNum, (unsigned)pbW, (unsigned)pbH, pbFb,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void picobloxExit() {
  if (!gPbActive && !pbFb && !pbViewMem) return;
  gPbActive = false;
  gPbNeedInit = false;
  pbAudioEngineStop();
  if (pbFb) { free(pbFb); pbFb = nullptr; }
  if (pbViewMem) { free(pbViewMem); pbViewMem = nullptr; }
  pbRolling = false;
  pbResetTouchState();
  sPbPwrPrev = false; sPbPwrTapPending = false; sPbPwrDownAt = 0; sPbPwrTapAt = 0;
  portENTER_CRITICAL(&mux);
  rxTail = rxHead;
  portEXIT_CRITICAL(&mux);
  lastUserAt = millis();
  bgmRequestStop();
  page = 0;
  onWaitScreen = true;
  standbyUiResetTouchState();
  drawWaiting(bleConnected ? WAIT_READY : WAIT_NOLINK);
  needFlush = true;
  Serial.printf("[pbl] exit -> menu (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void picobloxPrepareSnapshot() {
  if (!gPbActive || !pbFb) return;
  if (!pbViewMem) pbViewMem = (uint16_t *)ps_malloc((size_t)PB_VIEW * PB_VIEW * sizeof(uint16_t));
  if (!pbViewMem) { Serial.println("[pbl] snapshot view alloc failed (ignore)"); return; }
  uint16_t *dst = pbViewMem;
  for (int ly = PB_LOG_CROP; ly < PB_LOG_CROP + 120; ly++) {
    const uint16_t *src = pbFb + (size_t)ly * PB_LW + PB_LOG_CROP;
    uint16_t *row = dst;
    for (int i = 0; i < 120; i++) {
      const uint16_t c = src[i];
      row[0] = c; row[1] = c; row[2] = c;
      row += 3;
    }
    const uint16_t *r0 = dst;
    memcpy(dst + PB_VIEW, r0, PB_VIEW * sizeof(uint16_t));
    memcpy(dst + PB_VIEW * 2, r0, PB_VIEW * sizeof(uint16_t));
    dst += PB_VIEW * 3;
  }
}

void picobloxLoop() {
  if (!gPbActive) return;
  if (gPbNeedInit) {
    gPbNeedInit = false;
    pbInitOnce();
    if (!gPbActive) return;
  }
  if (powerConfirmActive() || powerConfirmLongPressTick(millis())) {
    const bool still = powerConfirmTouchTick(millis());
    if (!still) {
      pbTouchDown = false; pbPendingTap = false; pbLastTapValid = false;
      pbNextFrameUs = micros();
      delay(1);
      return;
    }
    if (powerConfirmNeedsRedraw()) {
      pbPresent();
      powerConfirmClearDirty();
    }
    delay(5);
    return;
  }

  pbPowerPoll();
  if (!gPbActive) return;
  pbTouchPoll(millis());
  const uint32_t nowUs = micros();
  if ((int32_t)(nowUs - pbNextFrameUs) >= 0) {
    int steps = 0;
    while ((int32_t)(nowUs - pbNextFrameUs) >= 0 && steps < 3) {
      pbStep();
      pbNextFrameUs += PB_FRAME_US;
      steps++;
    }
    if ((int32_t)(nowUs - pbNextFrameUs) > 80000) pbNextFrameUs = nowUs + PB_FRAME_US;
    const uint32_t r0 = micros();
    pbRender();
    pbLastRenderUs = micros() - r0;
    pbPresent();
    lastUserAt = millis();
  }
  delay(1);
}

// ---------------------------------------------------------------------------
// Debug / simulation API
// ---------------------------------------------------------------------------
void picobloxPrintState() {
  Serial.printf("PBL active=%d stage=%u %ux%u state=%u split=%d orient=%u ax=%d ay=%d cube0=(%d,%d) cube1=(%d,%d) active=%u moves=%lu zoom=%.2f solid=%d roll=%d fall=%lu win=%lu frames=%lu tip=%d,%.2f fmode=%u fdrop=%.2f fnm=%.2f fnl=%lu sup=%u heap_int=%u psram=%u aud=%d,%d,%lu,%lu\n",
                (int)gPbActive, (unsigned)pbStageNum, (unsigned)pbW, (unsigned)pbH,
                (unsigned)pbState, (int)pbSplit, (unsigned)pbOrient, pbAx, pbAy,
                pbCx[0], pbCy[0], pbCx[1], pbCy[1], (unsigned)pbActiveCube,
                (unsigned long)pbMoves, (double)pbZoom, (int)pbAllOccupiedSupported(),
                (int)pbRolling, (unsigned long)pbFallNl, (unsigned long)pbWinTimer,
                (unsigned long)pbFrameCount,
                (int)pbTipping, (double)pbTipF, (unsigned)pbFallMode, (double)pbFallDrop,
                (double)pbFallNM, (unsigned long)pbFallNl, (unsigned)pbNextSupport,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                (int)sPbAudWanted, (int)sPbAudRunning,
                (unsigned long)sPbAudEvents, (unsigned long)sPbAudPeak);
}

void picobloxDebugStage(int stage) {
  if (!gPbActive) return;
  pbLoadStage((uint8_t)stage);
  pbSaveStage(pbStageNum);
  Serial.printf("PBL_STAGE stage=%u grid=%ux%u\n", (unsigned)pbStageNum, (unsigned)pbW, (unsigned)pbH);
}

void picobloxDebugZoom() {
  pbZoomTarget = (pbZoomTarget > 0.75f) ? PB_ZOOM_OUT : PB_ZOOM_NORMAL;
  Serial.printf("PBL_ZOOM target=%.2f\n", (double)pbZoomTarget);
}

void picobloxDebugToggleCube() {
  pbToggleCube();
  Serial.printf("PBL_CUBE active=%u split=%d\n", (unsigned)pbActiveCube, (int)pbSplit);
}

void picobloxDebugReset() {
  if (!gPbActive) return;
  pbLoadStage(pbStageNum);
  Serial.printf("PBL_RESET stage=%u\n", (unsigned)pbStageNum);
}

void picobloxDebugSfx(int id) {
  if (!gPbActive) return;
  pbPlaySfx((uint8_t)id);
  Serial.printf("PBL_SFX id=%d\n", id);
}

void picobloxDebugPowerTap() {
  if (!gPbActive) return;
  if (pbPowerTapEvent(millis())) {
    Serial.println("[pbl] dbg power double-click -> exit");
    picobloxExit();
  } else {
    Serial.println("[pbl] dbg power tap 1/2");
  }
}
