#pragma once
// Long-press power key (3 s) -> on-screen confirmation -> display/panel power-down.
// The dialog is composited over both the game/menu frame and the serial screenshot buffer.
#include <Arduino.h>
#include "esp_sleep.h"
#include "RoundUi.h"

#define PWR_CARD_X0 38
#define PWR_CARD_X1 322
#define PWR_CARD_Y0 86
#define PWR_CARD_Y1 264
#define PWR_CARD_R 22

#define PWR_BTN_CANCEL_X0 52
#define PWR_BTN_CANCEL_X1 176
#define PWR_BTN_POWER_X0 184
#define PWR_BTN_POWER_X1 308
#define PWR_BTN_Y0 182
#define PWR_BTN_Y1 238
#define PWR_BTN_R 12
#define PWR_BTN_TEXT_Y 203

static const uint16_t PWR_COL_CARD_BG = ruiRgb(16, 24, 38);
static const uint16_t PWR_COL_CARD_BORDER = ruiRgb(242, 190, 72);
static const uint16_t PWR_COL_TITLE = ruiRgb(255, 255, 255);
static const uint16_t PWR_COL_SUBTITLE = ruiRgb(148, 166, 194);
static const uint16_t PWR_COL_CANCEL_FILL = ruiRgb(36, 48, 68);
static const uint16_t PWR_COL_CANCEL_PRESSED = ruiRgb(62, 82, 114);
static const uint16_t PWR_COL_CANCEL_BORDER = ruiRgb(102, 124, 156);
static const uint16_t PWR_COL_POWER_FILL = ruiRgb(188, 38, 42);
static const uint16_t PWR_COL_POWER_PRESSED = ruiRgb(238, 66, 60);
static const uint16_t PWR_COL_POWER_BORDER = ruiRgb(255, 124, 116);
static const uint16_t PWR_COL_BTN_TEXT = ruiRgb(255, 255, 255);

static bool gPowerDialogActive = false;
static bool gPowerDialogDirty = false;
static bool gPowerDialogAwaitRelease = false;
static bool gPowerDialogTouchDown = false;
static uint8_t gPowerDialogDownHit = 0;
static uint8_t gPowerDialogPressed = 0;
static uint8_t gPowerDialogTouchMiss = 0;
static uint32_t gPowerDialogTouchLastSeen = 0;
static bool gPowerKeyPrev = false;
static bool gPowerKeyLongFired = false;
static uint32_t gPowerKeyDownAt = 0;

static void powerConfirmStopAudio();   // provided by the minimal runtime

static bool powerConfirmActive() { return gPowerDialogActive; }
static bool powerConfirmNeedsRedraw() { return gPowerDialogActive && gPowerDialogDirty; }
static void powerConfirmClearDirty() { gPowerDialogDirty = false; }

static uint8_t powerConfirmHit(int x, int y) {
  if (x >= PWR_BTN_CANCEL_X0 && x <= PWR_BTN_CANCEL_X1 && y >= PWR_BTN_Y0 && y <= PWR_BTN_Y1) return 1;
  if (x >= PWR_BTN_POWER_X0 && x <= PWR_BTN_POWER_X1 && y >= PWR_BTN_Y0 && y <= PWR_BTN_Y1) return 2;
  return 0;
}

static void powerConfirmPowerOff() {
  gPowerDialogActive = false;
  gPowerDialogDirty = false;
  Serial.println("[pwr] confirmed -> power off");
  powerConfirmStopAudio();
  gpio_set_level((gpio_num_t)PA, 0);
  boardBrightness(0);
  if (panel) panel->sleepPanel();
  delay(40);
  // Release the battery latch (hard power-off on battery); USB-powered boards fall back to deep sleep.
  gpio_set_level((gpio_num_t)BOARD_BAT_LATCH_PIN, 0);
  delay(200);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  const uint32_t t0 = millis();
  while ((uint32_t)(millis() - t0) < 8000UL && digitalRead(BOARD_POWER_KEY_PIN) == LOW) delay(20);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BOARD_POWER_KEY_PIN, 0);
  Serial.println("[pwr] latch released; deep sleep fallback");
  Serial.flush();
  esp_deep_sleep_start();
  while (true) delay(1000);
}

static void powerConfirmOpenDialog() {
  if (gPowerDialogActive) return;
  gPowerDialogActive = true;
  gPowerDialogDirty = true;
  gPowerDialogAwaitRelease = true;
  gPowerDialogTouchDown = false;
  gPowerDialogDownHit = 0;
  gPowerDialogPressed = 0;
  gPowerDialogTouchMiss = 0;
  gPowerDialogTouchLastSeen = 0;
  Serial.println("[pwr] long press 3s -> confirm dialog");
}

// Polls the physical power key and opens the dialog once the 3 s hold threshold is reached.
// Call from the active screen loop; while the dialog is open the loop handles it separately.
static bool powerConfirmLongPressTick(unsigned long now) {
#ifdef BOARD_ROUND_DISPLAY
  const bool down = digitalRead(BOARD_POWER_KEY_PIN) == LOW;
  if (down && !gPowerKeyPrev) {
    gPowerKeyDownAt = now;
    gPowerKeyLongFired = false;
  }
  if (!down && gPowerKeyPrev) gPowerKeyLongFired = false;
  if (down && !gPowerKeyLongFired && (uint32_t)(now - gPowerKeyDownAt) >= KEY_HOLD_MS) {
    gPowerKeyLongFired = true;
    gPowerKeyPrev = down;
    powerConfirmOpenDialog();
    return true;
  }
  gPowerKeyPrev = down;
#else
  (void)now;
#endif
  return gPowerDialogActive;
}

// Returns true while the dialog is still open; false when it was cancelled.
static bool powerConfirmTouchTick(unsigned long now) {
  if (!gPowerDialogActive) return false;
  static unsigned long lastPoll = 0;
  if (now - lastPoll < 8UL) return true;
  lastPoll = now;
  if (!touchOK) return true;

  int16_t x[2] = {0}, y[2] = {0};
  touchIrq = false;
  const uint8_t n = touch.getPoint(x, y, 1);
  if (gPowerDialogAwaitRelease) {
    // Ignore any finger that was already on the glass when the dialog appeared.
    if (n == 0) gPowerDialogAwaitRelease = false;
    return true;
  }
  if (n > 0) {
    panelPointToLogical(x[0], y[0]);
    const int px = ((2 * (int)x[0] + 1) * PANEL_WIDTH) / (2 * PortScale::LOGICAL);
    const int py = ((2 * (int)y[0] + 1) * PANEL_HEIGHT) / (2 * PortScale::LOGICAL);
    const uint8_t hit = powerConfirmHit(px, py);
    gPowerDialogTouchLastSeen = now;
    gPowerDialogTouchMiss = 0;
    if (!gPowerDialogTouchDown) {
      gPowerDialogTouchDown = true;
      gPowerDialogDownHit = hit;
      if (hit && gPowerDialogPressed != hit) {
        gPowerDialogPressed = hit;
        gPowerDialogDirty = true;
      }
    } else {
      const uint8_t p = (hit == gPowerDialogDownHit) ? hit : 0;
      if (p != gPowerDialogPressed) {
        gPowerDialogPressed = p;
        gPowerDialogDirty = true;
      }
    }
  } else if (gPowerDialogTouchDown) {
    if (++gPowerDialogTouchMiss >= 3 && now - gPowerDialogTouchLastSeen >= 25UL) {
      gPowerDialogTouchMiss = 0;
      gPowerDialogTouchDown = false;
      const uint8_t hit = gPowerDialogDownHit;
      const uint8_t wasPressed = gPowerDialogPressed;
      gPowerDialogDownHit = 0;
      if (gPowerDialogPressed) {
        gPowerDialogPressed = 0;
        gPowerDialogDirty = true;
      }
      if (hit == 1 && wasPressed == 1) {
        gPowerDialogActive = false;
        gPowerDialogDirty = true;
        touchSwallowUntilRelease = true;
        Serial.println("[pwr] cancelled");
        return false;
      }
      if (hit == 2 && wasPressed == 2) {
        powerConfirmPowerOff();
        return false;
      }
    }
  }
  return true;
}

static void powerConfirmPixel(int x, int y, uint16_t src, uint16_t *out) {
  if (!gPowerDialogActive) {
    *out = src;
    return;
  }
  if (!ruiInRoundRect(x, y, PWR_CARD_X0, PWR_CARD_Y0, PWR_CARD_X1, PWR_CARD_Y1, PWR_CARD_R)) {
    *out = ruiDim(src, 3, 8);
    return;
  }
  if (!ruiInRoundRect(x, y, PWR_CARD_X0 + 3, PWR_CARD_Y0 + 3, PWR_CARD_X1 - 3, PWR_CARD_Y1 - 3, PWR_CARD_R - 3)) {
    *out = PWR_COL_CARD_BORDER;
    return;
  }
  if (ruiTextPixel(x, y, "POWER OFF?", 2, 180, 108)) {
    *out = PWR_COL_TITLE;
    return;
  }
  if (ruiTextPixel(x, y, "LONG PRESS", 1, 180, 146)) {
    *out = PWR_COL_SUBTITLE;
    return;
  }
  const bool inCancel = ruiInRoundRect(x, y, PWR_BTN_CANCEL_X0, PWR_BTN_Y0, PWR_BTN_CANCEL_X1, PWR_BTN_Y1, PWR_BTN_R);
  if (inCancel) {
    const bool border = !ruiInRoundRect(x, y, PWR_BTN_CANCEL_X0 + 1, PWR_BTN_Y0 + 1, PWR_BTN_CANCEL_X1 - 1, PWR_BTN_Y1 - 1, PWR_BTN_R - 1);
    if (border) *out = PWR_COL_CANCEL_BORDER;
    else if (gPowerDialogPressed == 1) *out = PWR_COL_CANCEL_PRESSED;
    else if (ruiTextPixel(x, y, "CANCEL", 2, (PWR_BTN_CANCEL_X0 + PWR_BTN_CANCEL_X1) / 2, PWR_BTN_TEXT_Y)) *out = PWR_COL_BTN_TEXT;
    else *out = PWR_COL_CANCEL_FILL;
    return;
  }
  const bool inPower = ruiInRoundRect(x, y, PWR_BTN_POWER_X0, PWR_BTN_Y0, PWR_BTN_POWER_X1, PWR_BTN_Y1, PWR_BTN_R);
  if (inPower) {
    const bool border = !ruiInRoundRect(x, y, PWR_BTN_POWER_X0 + 1, PWR_BTN_Y0 + 1, PWR_BTN_POWER_X1 - 1, PWR_BTN_Y1 - 1, PWR_BTN_R - 1);
    if (border) *out = PWR_COL_POWER_BORDER;
    else if (gPowerDialogPressed == 2) *out = PWR_COL_POWER_PRESSED;
    else if (ruiTextPixel(x, y, "POWER OFF", 2, (PWR_BTN_POWER_X0 + PWR_BTN_POWER_X1) / 2, PWR_BTN_TEXT_Y)) *out = PWR_COL_BTN_TEXT;
    else *out = PWR_COL_POWER_FILL;
    return;
  }
  *out = PWR_COL_CARD_BG;
}

// Apply the dialog to one already byte-swapped RGB565 streaming row.
static void powerConfirmOverlayRowSwapped(uint16_t *dst, int py, int x0, int w) {
  if (!gPowerDialogActive) return;
  if (py < 0 || py >= PANEL_HEIGHT) return;
  for (int i = 0; i < w; i++) {
    const int px = x0 + i;
    if (px < 0 || px >= PANEL_WIDTH) continue;
    const uint16_t s = dst[i];
    const uint16_t host = (uint16_t)((s >> 8) | (s << 8));
    uint16_t out = host;
    powerConfirmPixel(px, py, host, &out);
    dst[i] = (uint16_t)((out >> 8) | (out << 8));
  }
}

// Apply the dialog to a host-order 360x360 RGB565 buffer (serial screenshot export).
static void powerConfirmApplySnapshot(uint16_t *fb, int w, int h) {
  if (!gPowerDialogActive || !fb) return;
  if (w <= 0 || h <= 0) return;
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      const int sx = x * PANEL_WIDTH / w;
      const int sy = y * PANEL_HEIGHT / h;
      uint16_t out = fb[y * w + x];
      powerConfirmPixel(sx, sy, fb[y * w + x], &out);
      fb[y * w + x] = out;
    }
  }
}
