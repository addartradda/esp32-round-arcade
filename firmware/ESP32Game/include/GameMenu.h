#pragma once
// Boot game-selection menu for the combined four-game firmware.
// Four touch cards launch Birds and Saws, Pinballvania, Pixel Flight or Picoblox.
#include <Arduino.h>
#include "RoundUi.h"

#define RM_CARD_X0 62
#define RM_CARD_X1 298
#define RM_CARD_R 14
#define RM_CARD_COUNT 4
#define RM_CARD_H 51

static const int16_t RM_CARD_Y0[RM_CARD_COUNT] = {54, 113, 172, 231};
static const char *const RM_TITLES[RM_CARD_COUNT] = {"BIRDS AND SAWS", "PINBALLVANIA", "PIXEL FLIGHT", "PICOBLOX"};
static const char *const RM_SUBTITLES[RM_CARD_COUNT] = {"JUMP AND DODGE", "TILT PINBALL", "FLIGHT COMBAT", "ROLL THE BLOCK"};

static const uint16_t RM_COL_BG_TOP = ruiRgb(8, 13, 25);
static const uint16_t RM_COL_BG_BOTTOM = ruiRgb(20, 30, 50);
static const uint16_t RM_COL_RING = ruiRgb(34, 56, 94);
static const uint16_t RM_COL_HEADER = ruiRgb(255, 255, 255);
static const uint16_t RM_COL_ACCENT_LINE = ruiRgb(242, 190, 72);
static const uint16_t RM_COL_FOOTER = ruiRgb(138, 154, 180);
static const uint16_t RM_COL_CARD_FILL = ruiRgb(24, 35, 56);
static const uint16_t RM_COL_CARD_FILL_PRESSED = ruiRgb(38, 58, 92);
static const uint16_t RM_COL_TITLE = ruiRgb(255, 255, 255);
static const uint16_t RM_COL_SUBTITLE = ruiRgb(176, 191, 214);
static const uint16_t RM_COL_ACCENT[RM_CARD_COUNT] = {
  ruiRgb(242, 184, 75),   // BAS: amber
  ruiRgb(232, 106, 138),  // PINBALL: coral pink
  ruiRgb(86, 200, 240),   // PIXEL FLIGHT: sky blue
  ruiRgb(172, 138, 255),  // PICOBLOX: violet
};

static bool gRoundMenuActive = false;
static bool gRoundMenuDirty = true;
static bool gRoundMenuTouchDown = false;
static uint8_t gRoundMenuDownHit = 255;
static uint8_t gRoundMenuPressed = 255;
static uint8_t gRoundMenuTouchMiss = 0;
static uint32_t gRoundMenuTouchLastSeen = 0;
static uint16_t *gRoundMenuView = nullptr;

static bool roundMenuActive() { return gRoundMenuActive; }

static uint8_t roundMenuHit(int x, int y) {
  if (x < RM_CARD_X0 || x > RM_CARD_X1) return 255;
  for (int i = 0; i < RM_CARD_COUNT; i++) {
    if (y >= RM_CARD_Y0[i] && y <= RM_CARD_Y0[i] + RM_CARD_H - 1) return (uint8_t)i;
  }
  return 255;
}

static void roundMenuPixel(int x, int y, uint16_t *out) {
  if (y == 42 && x >= 126 && x <= 234) {
    *out = RM_COL_ACCENT_LINE;
    return;
  }
  if (ruiTextPixel(x, y, "SELECT GAME", 2, 180, 20)) {
    *out = RM_COL_HEADER;
    return;
  }
  if (ruiTextPixel(x, y, "HOLD POWER: OFF", 1, 180, 319)) {
    *out = RM_COL_FOOTER;
    return;
  }
  for (int i = 0; i < RM_CARD_COUNT; i++) {
    const int y0 = RM_CARD_Y0[i];
    const int y1 = y0 + RM_CARD_H - 1;
    if (!ruiInRoundRect(x, y, RM_CARD_X0, y0, RM_CARD_X1, y1, RM_CARD_R)) continue;
    const uint16_t accent = RM_COL_ACCENT[i];
    const bool border = !ruiInRoundRect(x, y, RM_CARD_X0 + 2, y0 + 2, RM_CARD_X1 - 2, y1 - 2, RM_CARD_R - 2);
    if (border) {
      *out = (gRoundMenuPressed == i) ? ruiBlend(accent, ruiRgb(255, 255, 255), 1, 3) : accent;
      return;
    }
    if (x >= RM_CARD_X0 + 8 && x <= RM_CARD_X0 + 14 && y >= y0 + 9 && y <= y1 - 9) {
      *out = accent;
      return;
    }
    if (ruiTextPixel(x, y, RM_TITLES[i], 2, 180, y0 + 7)) {
      *out = RM_COL_TITLE;
      return;
    }
    if (ruiTextPixel(x, y, RM_SUBTITLES[i], 1, 180, y0 + 32)) {
      *out = (gRoundMenuPressed == i) ? ruiBlend(accent, ruiRgb(255, 255, 255), 1, 2) : RM_COL_SUBTITLE;
      return;
    }
    *out = (gRoundMenuPressed == i) ? RM_COL_CARD_FILL_PRESSED : RM_COL_CARD_FILL;
    return;
  }
  // Dark vertical gradient plus a faint circular edge ring for the round panel.
  const int t = (y * 31) / (PANEL_HEIGHT - 1);
  uint16_t bg = ruiBlend(RM_COL_BG_TOP, RM_COL_BG_BOTTOM, (uint8_t)t, 31);
  const int dx = x - 180;
  const int dy = y - 180;
  const int r2 = dx * dx + dy * dy;
  if (r2 >= 162 * 162 && r2 <= 165 * 165) bg = RM_COL_RING;
  *out = bg;
}

static void roundMenuStreamFillRow(uint16_t *dstSwapped, int py, int w, void *ctx) {
  (void)ctx;
  for (int i = 0; i < w; i++) {
    uint16_t host = 0;
    if (py >= 0 && py < PANEL_HEIGHT && i >= 0 && i < PANEL_WIDTH) roundMenuPixel(i, py, &host);
    dstSwapped[i] = (uint16_t)((host >> 8) | (host << 8));
  }
}

static void roundMenuPresent() {
  fastPushStreamRows(0, 0, PANEL_WIDTH, PANEL_HEIGHT, roundMenuStreamFillRow, nullptr);
  gRoundMenuDirty = false;
}

static void roundMenuTouchReset(bool markDirty) {
  const bool had = gRoundMenuTouchDown || gRoundMenuPressed != 255;
  gRoundMenuTouchDown = false;
  gRoundMenuDownHit = 255;
  gRoundMenuPressed = 255;
  gRoundMenuTouchMiss = 0;
  if (markDirty && had) gRoundMenuDirty = true;
}

static void roundMenuLaunch(uint8_t index) {
  if (index >= RM_CARD_COUNT) return;
  gRoundMenuActive = false;
  gRoundMenuDirty = false;
  roundMenuTouchReset(false);
  gMenuReturnRequested = false;
  Serial.printf("[menu] launch %s\n", RM_TITLES[index]);
  if (index == 0) basGameStart();
  else if (index == 1) pinballGameStart();
  else if (index == 2) pixelFlightStart();
  else picobloxStart();
  if (!basGameActive() && !pinballGameActive() && !pixelFlightActive() && !picobloxActive()) {
    Serial.println("[menu] launch failed");
    gRoundMenuActive = true;
    gRoundMenuDirty = true;
  }
}

static void roundMenuEnter() {
  gRoundMenuActive = true;
  gRoundMenuDirty = true;
  gMenuReturnRequested = false;
  roundMenuTouchReset(false);
  touchSwallowUntilRelease = true;
  lastUserAt = millis();
  Serial.println("[menu] enter");
  roundMenuPresent();
  lastUserAt = millis();
}

static void roundMenuTouchPoll(unsigned long now) {
  static unsigned long lastPoll = 0;
  if (now - lastPoll < 8UL) return;
  lastPoll = now;
  if (!touchOK) return;
  if (touchSwallowUntilRelease) {
    int16_t sx[2] = {0}, sy[2] = {0};
    touchIrq = false;
    if (touch.getPoint(sx, sy, 1) == 0) touchSwallowUntilRelease = false;
    return;
  }
  int16_t x[2] = {0}, y[2] = {0};
  touchIrq = false;
  const uint8_t n = touch.getPoint(x, y, 1);
  if (n > 0) {
    panelPointToLogical(x[0], y[0]);
    const int px = ((2 * (int)x[0] + 1) * PANEL_WIDTH) / (2 * PortScale::LOGICAL);
    const int py = ((2 * (int)y[0] + 1) * PANEL_HEIGHT) / (2 * PortScale::LOGICAL);
    const uint8_t hit = roundMenuHit(px, py);
    gRoundMenuTouchLastSeen = now;
    gRoundMenuTouchMiss = 0;
    if (!gRoundMenuTouchDown) {
      gRoundMenuTouchDown = true;
      gRoundMenuDownHit = hit;
      if (hit < RM_CARD_COUNT) {
        gRoundMenuPressed = hit;
        gRoundMenuDirty = true;
      }
    } else {
      const uint8_t p = (hit == gRoundMenuDownHit && hit < RM_CARD_COUNT) ? hit : 255;
      if (p != gRoundMenuPressed) {
        gRoundMenuPressed = p;
        gRoundMenuDirty = true;
      }
    }
  } else if (gRoundMenuTouchDown) {
    if (++gRoundMenuTouchMiss >= 3 && now - gRoundMenuTouchLastSeen >= 25UL) {
      gRoundMenuTouchMiss = 0;
      gRoundMenuTouchDown = false;
      const uint8_t hit = gRoundMenuDownHit;
      const uint8_t wasPressed = gRoundMenuPressed;
      gRoundMenuDownHit = 255;
      if (gRoundMenuPressed != 255) {
        gRoundMenuPressed = 255;
        gRoundMenuDirty = true;
      }
      if (hit < RM_CARD_COUNT && wasPressed == hit) roundMenuLaunch(hit);
    }
  }
}

static void roundMenuLoop() {
  if (!gRoundMenuActive) return;
  if (powerConfirmActive() || powerConfirmLongPressTick(millis())) {
    roundMenuTouchReset(false);
    const bool still = powerConfirmTouchTick(millis());
    if (!still) {
      gRoundMenuDirty = true;
      delay(1);
      return;
    }
    if (powerConfirmNeedsRedraw()) {
      roundMenuPresent();
      powerConfirmClearDirty();
    }
    delay(5);
    return;
  }
  roundMenuTouchPoll(millis());
  if (gRoundMenuActive && gRoundMenuDirty) roundMenuPresent();
  delay(2);
}

static const uint16_t *roundMenuPrepareSnapshot() {
  if (!gRoundMenuView) {
    gRoundMenuView = (uint16_t *)ps_malloc((size_t)PANEL_WIDTH * PANEL_HEIGHT * sizeof(uint16_t));
  }
  if (!gRoundMenuView) {
    Serial.println("[menu] snapshot alloc failed");
    return nullptr;
  }
  for (int y = 0; y < PANEL_HEIGHT; y++) {
    for (int x = 0; x < PANEL_WIDTH; x++) {
      uint16_t c = 0;
      roundMenuPixel(x, y, &c);
      gRoundMenuView[y * PANEL_WIDTH + x] = c;
    }
  }
  return gRoundMenuView;
}
