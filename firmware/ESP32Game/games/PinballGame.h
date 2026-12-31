#pragma once
// Pinballvania - native C++ port of the PICO-8 game by guerragames for ESP32-S3 360x360 round display.
// Original game: pinballvania-2.p8.png by guerragames (PICO-8 BBS).
// Rendering: 128x128 logical resolution scaled 3x and center-cropped to 360x360; 60 Hz fixed step.
// Audio: PICO-8 4-channel music + 2-voice SFX synthesized in real time over I2S.
// Controls: tilt left/right = flippers; short tap = continue/launch; long press = fast-drop;
// double-click physical power key = return to the game menu; long-press 3 s = power-off confirm.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "../resources/PinballGameAssets.h"
#include "../resources/PinballAudioAssets.h"

bool pinballGameActive();
void pinballGameStart();
void pinballGameExit();
void pinballGameLoop();
void pinballGameDebugTouch(int x, int y, int down);
void pinballGameDebugTap();
void pinballGameDebugPowerTap();
void pinballGamePrintState();
const uint16_t *pinballGameViewPtr();
void pinballGamePrepareSnapshot();
void pinballGameDebugTilt(const char *arg);
void pinballGameDebugGrav(const char *arg);
void pinballGameDebugRot(const char *arg);
void pinballGameDebugDrop(int on);
void pinballGameDebugLevel(int lv);
void pinballGameResetProgress();
void pinballGameWipeProgress();
void pinballGameDebugNvsRead();
void pinballGameDebugNvsSave(int lv, int ngp, float gt);

// ---------------------------------------------------------------------------
// Constants / helpers
// ---------------------------------------------------------------------------
#define PIN_W 128
#define PIN_H 128
#define PIN_VIEW 360
#define PIN_SCALE 3
#define PIN_CROP 12
#define PIN_LOG_CROP 4
#define PIN_LOG_SPAN 120
#define PIN_MAX_CIRCLES 32
#define PIN_PICKUP_COUNT 400
#define PIN_PART_COUNT 401
#define PIN_LEVEL_MAX 20
#define PIN_PI_F 3.14159265358979323846f
#define PIN_LONGPRESS_MS 300UL

static inline float pinFloorF(float v) { return floorf(v); }
static inline float pinAbsF(float v) { return fabsf(v); }
static inline float pinMinF(float a, float b) { return a < b ? a : b; }
static inline float pinMaxF(float a, float b) { return a > b ? a : b; }
static inline int pinMinI(int a, int b) { return a < b ? a : b; }
static inline int pinMaxI(int a, int b) { return a > b ? a : b; }
static inline float pinClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float pinSin(float turns) { return -sinf(turns * 2.0f * PIN_PI_F); }   // PICO-8 sin() (clockwise turns)
static inline float pinCos(float turns) { return cosf(turns * 2.0f * PIN_PI_F); }
// PICO-8 atan2(dx, dy): returns turns, cos(a)~dx, sin_p8(a)~dy
static inline float pinAtan2(float dx, float dy) { return atan2f(-dy, dx) * (1.0f / (2.0f * PIN_PI_F)); }
static inline float pinSqrt(float v) { return v > 0.0f ? sqrtf(v) : 0.0f; }
// Lua modulo (result has sign of positive divisor)
static inline float pinMod(float a, float b) {
  if (b <= 0.0f) return 0.0f;
  return a - floorf(a / b) * b;
}
static inline float pinMid(float a, float b, float c) {
  return pinMaxF(pinMinF(a, b), pinMinF(pinMaxF(a, b), c));
}
static inline float pinMag(float x, float y) {
  const float ax = pinAbsF(x), ay = pinAbsF(y);
  const float d = pinMaxF(ax, ay);
  if (d <= 0.0f) return 0.0f;
  const float n = pinMinF(ax, ay) / d;
  return sqrtf(n * n + 1.0f) * d;
}
static inline void pinNormalize(float x, float y, float *nx, float *ny, float *m) {
  const float mm = pinMag(x, y);
  if (mm <= 0.0f) { *nx = 0.0f; *ny = 0.0f; *m = 0.0f; return; }
  *nx = x / mm; *ny = y / mm; *m = mm;
}
static inline float pinSign(float v) { return v < 0.0f ? -1.0f : 1.0f; }

// ---------------------------------------------------------------------------
// Game data (allocated in PSRAM at game start, freed on exit)
// ---------------------------------------------------------------------------
struct PinCircle {
  float x, y, r;
  int i;
  int obstacle_count;
  float obstacle_r, base_obstacle_r;
  float mx[8], my[8], dx[8], dy[8];
  float boss_damaged_t, bumped_t, ot;
  int pickup_count;
  int last_circle;              // -1 = nil
  uint8_t is_moving, is_bumper, is_expanding, is_boss, boss_damaged_done;
};
struct PinPickup {
  float t, x, y;
  int circle;
  uint8_t active;
};
struct PinPart {
  float t, x, y, vx, vy, g, d, s, ds;
  uint8_t c, bc, f;
};
struct PinPlayer {
  float radius, lx, ly, x, y, vx, vy;
};
struct PinDrawCirc {
  float x, y, r, obs_r;
  int ci;
};

static uint8_t *gPinFb = nullptr;          // 128x128 indexed screen (0x6000)
static uint8_t *gPinBg = nullptr;          // 128x128 persistent background canvas (0x0)
static PinPickup *gPinPickups = nullptr;   // [PIN_PICKUP_COUNT+1] (1-based)
static PinPart *gPinParts = nullptr;       // [PIN_PART_COUNT+1] (1-based)
static PinCircle *gPinCircles = nullptr;   // [PIN_MAX_CIRCLES]
static void *gPinStateMem = nullptr;
static uint16_t *gPinViewMem = nullptr;    // 360x360 RGB565 snapshot buffer (lazy)

static float pinTimeSec = 0.0f;
static float pinCpuEst = 0.5f;

// camera / screenshake
static float pinShakeX = 0.0f, pinShakeY = 0.0f, pinShakeMaxRadius = 0.0f, pinShakeTime = 0.0f;
static float pinCamA = 0.0f, pinCamAA = 0.0005f, pinCamVA = 0.0f, pinCamS = 0.0f, pinCamTransS = 1.0f;
static float pinCamX = 0.0f, pinCamY = 0.0f;
static float pinCamMat[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
static int pinCamIx = 0, pinCamIy = 0;

// gameplay state
static PinPlayer pinPlayer;
static int pinCircleCount = 0;
static int pinCurrentLevel = 1, pinNextLevel = 1, pinMaxLevel = 20, pinNewGamePlus = 0;
static int pinBossLevel = 0, pinBossHealth = 0, pinMaxBossHealth = 0;
static bool pinIsTitleLevel = true, pinIsBossLevel = false;
static bool pinGameFinished = false, pinLevelFinished = false, pinLevelNextLevel = false;
static float pinLevelFinishedT = 0.0f, pinLevelT = 0.0f;
static float pinLevelRadius = 1024.0f;
static int pinStartCircle = 0, pinGoalCircle = 0, pinCurrentCircle = 0, pinObjectiveCircle = -1;
static float pinGameTime = 0.0f, pinGameSaved = 0.0f;
static bool pinDebugNoSave = false;     // debug RESET sandbox: suppress NVS writes for this session
static float pinPlayerT = 0.0f, pinPlayerFlash = 0.0f;
static uint8_t pinTitleText[8][54];

static bool pinTiltCalOk = false;       // 标零有效（NVS pin_tz_ok）
static float pinTiltZeroAng = 0.0f;     // 标零方向 atan2(ay,ax)（弧度）
static int pinTiltSens = 2;             // 灵敏度 1=低 2=中 3=高（NVS pin_sens）
static char pinToastText[24] = "";
static uint32_t pinToastUntil = 0;
static int pinToastCol = 7;

// parts cursor
static int pinPartsNext = 1;
static float pinPartsBlink = 0.0f;
// pickups cursor
static int pinPickupsNext = 1, pinPickupsActiveCount = 0, pinPickupsTotal = 0;

// arrow
static float pinArrowX = 80.0f, pinArrowY = 80.0f, pinArrowTx = 80.0f, pinArrowTy = 80.0f;
static float pinArrowNx = 1.0f, pinArrowNy = 0.0f, pinArrowScale = 1.0f;
static float pinArrowDisabledT = 5.0f;
static const float kPinArrowPts[9][2] = {
  {0, 0}, {2, 2}, {1, 2}, {1, 4}, {-1, 4}, {-1, 2}, {-2, 2}, {0, 0}, {0, 0}
};

// PICO-8 RNG state (xorshift-ish two-word LCG from PICO-8/femto8)
static uint32_t pinRngHi = 0x60009755U, pinRngLo = 0xdeadbeefU;

// ---------------------------------------------------------------------------
// Forward declarations
// ---------------------------------------------------------------------------
static void pinSfx(int id);
static void pinAudioMusic(int pattern, uint16_t fadeMs);
static void pinAudioEngineStart(void);
static void pinAudioEngineStop(void);
static bool pinAudioWanted(void);
static void pinAudioServiceRun(void);

// ---------------------------------------------------------------------------
// PICO-8 drawing primitives (indexed 128x128 framebuffer gPinFb)
// ---------------------------------------------------------------------------
static uint16_t pinFillp = 0;
static bool pinFillpActive = false;

static inline void pinPutScreen(int sx, int sy, int c) {
  if ((unsigned)sx >= (unsigned)PIN_W || (unsigned)sy >= (unsigned)PIN_H) return;
  uint8_t cc;
  if (pinFillpActive) {
    const unsigned bit = (unsigned)(((3 - sy) & 3) * 4 + ((3 - sx) & 3));
    const bool on = ((pinFillp >> bit) & 1U) != 0U;
    cc = (uint8_t)(on ? ((c >> 4) & 15) : (c & 15));
  } else {
    cc = (uint8_t)(c & 15);
  }
  gPinFb[(size_t)sy * PIN_W + sx] = cc;
}
static inline void pinPutWorld(int x, int y, int c) { pinPutScreen(x - pinCamIx, y - pinCamIy, c); }

static inline void pinHlineScreen(int x0, int x1, int y, int c) {
  if (y < 0 || y >= PIN_H) return;
  if (x0 < 0) x0 = 0;
  if (x1 >= PIN_W) x1 = PIN_W - 1;
  if (x0 > x1) return;
  if (!pinFillpActive) {
    memset(gPinFb + (size_t)y * PIN_W + x0, (uint8_t)(c & 15), (size_t)(x1 - x0 + 1));
  } else {
    for (int x = x0; x <= x1; x++) pinPutScreen(x, y, c);
  }
}
static inline void pinVlineScreen(int x, int y0, int y1, int c) {
  if (x < 0 || x >= PIN_W) return;
  if (y0 < 0) y0 = 0;
  if (y1 >= PIN_H) y1 = PIN_H - 1;
  if (y0 > y1) return;
  if (!pinFillpActive) {
    uint8_t *p = gPinFb + (size_t)y0 * PIN_W + x;
    const uint8_t cc = (uint8_t)(c & 15);
    for (int y = y0; y <= y1; y++, p += PIN_W) *p = cc;
  } else {
    for (int y = y0; y <= y1; y++) pinPutScreen(x, y, c);
  }
}

static void pinPset(float fx, float fy, int c) {
  pinPutWorld((int)pinFloorF(fx), (int)pinFloorF(fy), c);
}
static int pinPget(float fx, float fy) {
  const int sx = (int)pinFloorF(fx) - pinCamIx;
  const int sy = (int)pinFloorF(fy) - pinCamIy;
  if ((unsigned)sx >= (unsigned)PIN_W || (unsigned)sy >= (unsigned)PIN_H) return 0;
  return (int)gPinFb[(size_t)sy * PIN_W + sx];
}
static void pinRectfill(float fx0, float fy0, float fx1, float fy1, int c) {
  int x0 = (int)pinFloorF(fx0) - pinCamIx, x1 = (int)pinFloorF(fx1) - pinCamIx;
  int y0 = (int)pinFloorF(fy0) - pinCamIy, y1 = (int)pinFloorF(fy1) - pinCamIy;
  if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
  if (x1 < 0 || x0 >= PIN_W || y1 < 0 || y0 >= PIN_H) return;
  if (x0 < 0) x0 = 0;
  if (x1 >= PIN_W) x1 = PIN_W - 1;
  if (y0 < 0) y0 = 0;
  if (y1 >= PIN_H) y1 = PIN_H - 1;
  for (int y = y0; y <= y1; y++) pinHlineScreen(x0, x1, y, c);
}
static void pinRect(float fx0, float fy0, float fx1, float fy1, int c) {
  int x0 = (int)pinFloorF(fx0) - pinCamIx, x1 = (int)pinFloorF(fx1) - pinCamIx;
  int y0 = (int)pinFloorF(fy0) - pinCamIy, y1 = (int)pinFloorF(fy1) - pinCamIy;
  if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
  pinHlineScreen(x0, x1, y0, c);
  pinHlineScreen(x0, x1, y1, c);
  pinVlineScreen(x0, y0, y1, c);
  pinVlineScreen(x1, y0, y1, c);
}
static void pinLine(float fx0, float fy0, float fx1, float fy1, int c) {
  int x0 = (int)pinFloorF(fx0) - pinCamIx, y0 = (int)pinFloorF(fy0) - pinCamIy;
  int x1 = (int)pinFloorF(fx1) - pinCamIx, y1 = (int)pinFloorF(fy1) - pinCamIy;
  if ((x0 < 0 && x1 < 0) || (x0 >= PIN_W && x1 >= PIN_W) ||
      (y0 < 0 && y1 < 0) || (y0 >= PIN_H && y1 >= PIN_H)) return;
  if (y0 == y1) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    pinHlineScreen(x0, x1, y0, c);
    return;
  }
  if (x0 == x1) {
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    pinVlineScreen(x0, y0, y1, c);
    return;
  }
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    pinPutScreen(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

// PICO-8 midpoint circle (matches femto8 draw_oval/circfill semantics)
static inline void pinCircSeg(int xc, int yc, int x, int y, int c) {
  pinPutScreen(xc + x, yc + y, c);
  pinPutScreen(xc - x, yc + y, c);
  pinPutScreen(xc + x, yc - y, c);
  pinPutScreen(xc - x, yc - y, c);
  pinPutScreen(xc + y, yc + x, c);
  pinPutScreen(xc - y, yc + x, c);
  pinPutScreen(xc + y, yc - x, c);
  pinPutScreen(xc - y, yc - x, c);
}
static void pinCirc(float fx, float fy, float fr, int c) {
  const int r = (int)pinFloorF(fr);
  if (r <= 0) return;
  const int xc = (int)pinFloorF(fx) - pinCamIx, yc = (int)pinFloorF(fy) - pinCamIy;
  if (xc + r < 0 || xc - r >= PIN_W || yc + r < 0 || yc - r >= PIN_H) return;
  int x = 0, y = r;
  int d = 3 - 2 * r;
  pinCircSeg(xc, yc, x, y, c);
  while (y >= x) {
    x++;
    if (d > 0) { y--; d = d + 4 * (x - y) + 10; }
    else d = d + 4 * x + 6;
    pinCircSeg(xc, yc, x, y, c);
  }
}
static inline void pinCircfillSeg(int xc, int yc, int x, int y, int c) {
  pinHlineScreen(xc, xc + x, yc + y, c);
  pinHlineScreen(xc - x, xc, yc + y, c);
  pinHlineScreen(xc, xc + x, yc - y, c);
  pinHlineScreen(xc - x, xc, yc - y, c);
  pinHlineScreen(xc, xc + y, yc + x, c);
  pinHlineScreen(xc - y, xc, yc + x, c);
  pinHlineScreen(xc, xc + y, yc - x, c);
  pinHlineScreen(xc - y, xc, yc - x, c);
}
static void pinCircfill(float fx, float fy, float fr, int c) {
  const int r = (int)pinFloorF(fr);
  const int xc = (int)pinFloorF(fx) - pinCamIx, yc = (int)pinFloorF(fy) - pinCamIy;
  if (r < 0) return;
  if (r == 0) { pinPutScreen(xc, yc, c); return; }
  if (xc + r < 0 || xc - r >= PIN_W || yc + r < 0 || yc - r >= PIN_H) return;
  int x = 0, y = r;
  int d = 3 - 2 * r;
  pinCircfillSeg(xc, yc, x, y, c);
  while (y >= x) {
    x++;
    if (d > 0) { y--; d = d + 4 * (x - y) + 10; }
    else d = d + 4 * x + 6;
    pinCircfillSeg(xc, yc, x, y, c);
  }
}
static void pinSetFillp(int pattern) {
  pinFillp = (uint16_t)(pattern & 0xFFFF);
  pinFillpActive = (pinFillp != 0);
}

// Print using PICO-8 3x5 font (4px advance, 8 rows height, camera-aware)
static void pinPrint(const char *s, float fx, float fy, int c) {
  if (!s) return;
  int sx = (int)pinFloorF(fx) - pinCamIx;
  const int sy = (int)pinFloorF(fy) - pinCamIy;
  for (; *s; s++) {
    const unsigned ch = (unsigned char)*s;
    if (ch >= 32 && ch <= 127 && ch != ' ') {
      const uint8_t *g = PIN_FONT[ch - 32];
      for (int row = 0; row < 8; row++) {
        const uint8_t bits = g[row];
        if (!bits) continue;
        const int py = sy + row;
        if (py < 0 || py >= PIN_H) continue;
        for (int x = 0; x < 8; x++) {
          if ((bits & (1u << x)) == 0) continue;
          const int px = sx + x;
          if (px < 0 || px >= PIN_W) continue;
          if (pinFillpActive) pinPutScreen(px, py, c);
          else gPinFb[(size_t)py * PIN_W + px] = (uint8_t)(c & 15);
        }
      }
    }
    sx += 4;
  }
}

enum PinAlign { PIN_ALIGN_CENTER = 0, PIN_ALIGN_LEFT = 1, PIN_ALIGN_RIGHT = 2 };
static void pinPrintOutline(const char *t, float x, float y, int c, int bc, int align = PIN_ALIGN_CENTER) {
  const int n = (int)strlen(t);
  int ox = n * 2;
  if (align == PIN_ALIGN_LEFT) ox = 0;
  else if (align == PIN_ALIGN_RIGHT) ox = n * 4;
  const int tx = (int)pinFloorF(x) - ox;
  const int ty = (int)pinFloorF(y);
  pinPrint(t, (float)(tx - 1), (float)ty, bc);
  pinPrint(t, (float)(tx - 1), (float)(ty - 1), bc);
  pinPrint(t, (float)tx, (float)(ty - 1), bc);
  pinPrint(t, (float)(tx + 1), (float)(ty - 1), bc);
  pinPrint(t, (float)(tx + 1), (float)ty, bc);
  pinPrint(t, (float)(tx + 1), (float)(ty + 1), bc);
  pinPrint(t, (float)tx, (float)(ty + 1), bc);
  pinPrint(t, (float)(tx - 1), (float)(ty + 1), bc);
  pinPrint(t, (float)tx, (float)ty, c);
}

// ---------------------------------------------------------------------------
// PICO-8 RNG (same algorithm as femto8 p8_seed_rng_state / rnd)
// ---------------------------------------------------------------------------
static inline int32_t pinFix32(float v) { return (int32_t)lrintf(v * 65536.0f); }
static void pinSrand(float seedVal) {
  const uint32_t bits = (uint32_t)pinFix32(seedVal);
  uint32_t hi, lo;
  if (bits == 0) {
    hi = 0x60009755U; lo = 0xdeadbeefU;
  } else {
    const uint32_t seed = bits & 0x7FFFFFFFU;
    hi = seed ^ 0xbead29baU;
    lo = seed;
  }
  for (int i = 0; i < 32; i++) {
    hi = (hi << 16) | (hi >> 16);
    hi += lo;
    lo += hi;
  }
  pinRngHi = hi; pinRngLo = lo;
}
static inline uint32_t pinRngStep() {
  uint32_t hi = pinRngHi, lo = pinRngLo;
  hi = (hi << 16) | (hi >> 16);
  hi += lo;
  lo += hi;
  pinRngHi = hi; pinRngLo = lo;
  return hi;
}
static float pinRnd() {
  return (float)(pinRngStep() & 0xFFFFU) * (1.0f / 65536.0f);
}
static float pinRnd(float maxv) {
  const int32_t mf = pinFix32(maxv);
  if (mf <= 0) return 0.0f;
  return (float)(pinRngStep() % (uint32_t)mf) * (1.0f / 65536.0f);
}

// ---------------------------------------------------------------------------
// Audio engine (PICO-8 synth -> 48kHz I2S, runs inside beep task like BAS)
// ---------------------------------------------------------------------------
#define PIN_AUD_SR 48000
#define PIN_AUD_CHUNK 240
#define PIN_AUD_SFX_VOICES 2

struct PinAudVoice {
  bool active;
  bool isMusic;
  uint8_t sfx, noteIdx, pitch, wf, vol, eff, prevPitch, prevVol;
  uint32_t noteSamples, notePos;
  float phase;
  uint32_t noise;
};
static PinAudVoice sPinMus[4];
static PinAudVoice sPinSfx[PIN_AUD_SFX_VOICES];
static float sPinFreq[64];
static bool sPinFreqReady = false;

struct PinAudEvent { uint8_t type, a; uint16_t b; };
static PinAudEvent sPinEvQ[16];
static volatile uint8_t sPinEvHead = 0, sPinEvTail = 0;
static volatile bool sPinAudWanted = false;
static volatile bool sPinAudRunning = false;
static volatile uint32_t sPinAudBlocks = 0, sPinAudPeak = 0, sPinAudErr = 0, sPinAudEvents = 0;
static bool sPinMusPlaying = false, sPinMusStopping = false;
static uint8_t sPinMusPattern = 0;
static uint32_t sPinPatternPos = 0, sPinPatternLen = 0;
static float sPinMusGain = 1.0f, sPinMusGainTarget = 1.0f, sPinMusFadeStep = 0.0f;
static uint8_t sPinSfxNext = 0;

static void pinAudPushEvent(uint8_t type, uint8_t a, uint16_t b) {
  portENTER_CRITICAL(&mux);
  const uint8_t nt = (uint8_t)((sPinEvTail + 1U) & 15U);
  if (nt != sPinEvHead) {
    sPinEvQ[sPinEvTail].type = type; sPinEvQ[sPinEvTail].a = a; sPinEvQ[sPinEvTail].b = b;
    sPinEvTail = nt;
  }
  portEXIT_CRITICAL(&mux);
}
static inline float pinAudFreqAt(float p) {
  if (p < 0.0f) p = 0.0f;
  if (p > 63.0f) p = 63.0f;
  const int i = (int)p;
  if (i >= 63) return sPinFreq[63];
  return sPinFreq[i] + (sPinFreq[i + 1] - sPinFreq[i]) * (p - (float)i);
}
static void pinAudLoadNote(PinAudVoice *v, uint8_t sfx, uint8_t idx) {
  const uint16_t w = PIN_SFX_NOTES[sfx][idx & 31];
  v->sfx = sfx; v->noteIdx = idx;
  v->pitch = (uint8_t)(w & 0x3F);
  v->wf = (uint8_t)((w >> 6) & 7);
  v->vol = (uint8_t)((w >> 9) & 7);
  v->eff = (uint8_t)((w >> 12) & 7);
  const uint32_t dur = (uint32_t)(PIN_SFX_SPEED[sfx] + 1U) * 375U;   // (speed+1)/128 s @48k
  v->noteSamples = dur ? dur : 375U;
  v->notePos = 0;
}
static void pinAudStartVoice(PinAudVoice *v, uint8_t sfx, bool isMusic) {
  memset(v, 0, sizeof(*v));
  v->active = true; v->isMusic = isMusic;
  v->phase = 0.0f;
  v->noise = 0x9E3779B9U ^ ((uint32_t)sfx * 0x85EBCA6BU);
  v->prevPitch = 0; v->prevVol = 0;
  pinAudLoadNote(v, sfx, 0);
}
static void pinAudStopMusicVoices(void) {
  for (int i = 0; i < 4; i++) sPinMus[i].active = false;
}
static void pinAudStartMusicPattern(uint8_t pat) {
  if (pat >= PIN_MUSIC_COUNT) pat = 0;
  sPinMusPattern = pat;
  sPinPatternPos = 0;
  uint32_t len = 0;
  for (int i = 0; i < 4; i++) {
    const uint8_t ch = PIN_MUSIC_CH[pat][i];
    if (ch == 0xFF || ch >= PIN_SFX_COUNT) { sPinMus[i].active = false; continue; }
    pinAudStartVoice(&sPinMus[i], ch, true);
    const uint32_t dur = (uint32_t)(PIN_SFX_SPEED[ch] + 1U) * 375U * 32U;
    if (dur > len) len = dur;
  }
  sPinPatternLen = len ? len : (17U * 375U * 32U);
}
static void pinAudDrainEvents(void) {
  for (;;) {
    PinAudEvent ev;
    bool has = false;
    portENTER_CRITICAL(&mux);
    if (sPinEvHead != sPinEvTail) {
      ev = sPinEvQ[sPinEvHead];
      sPinEvHead = (uint8_t)((sPinEvHead + 1U) & 15U);
      has = true;
    }
    portEXIT_CRITICAL(&mux);
    if (!has) break;
    sPinAudEvents++;
    if (ev.type == 1 && ev.a < PIN_SFX_COUNT) {
      int slot = -1;
      for (int i = 0; i < PIN_AUD_SFX_VOICES; i++) if (!sPinSfx[i].active) { slot = i; break; }
      if (slot < 0) { slot = sPinSfxNext; sPinSfxNext = (uint8_t)((sPinSfxNext + 1U) % PIN_AUD_SFX_VOICES); }
      pinAudStartVoice(&sPinSfx[slot], ev.a, false);
    } else if (ev.type == 2) {
      if (ev.a == 0xFF) {
        if (sPinMusPlaying) {
          if (ev.b == 0) {
            pinAudStopMusicVoices();
            sPinMusPlaying = false; sPinMusStopping = false;
            sPinMusGain = 0.0f; sPinMusGainTarget = 0.0f; sPinMusFadeStep = 0.0f;
          } else {
            sPinMusStopping = true;
            sPinMusGainTarget = 0.0f;
            const float n = (float)ev.b * (float)PIN_AUD_SR / 1000.0f;
            sPinMusFadeStep = 1.0f / (n > 1.0f ? n : 1.0f);
          }
        }
      } else if (ev.a < PIN_MUSIC_COUNT) {
        pinAudStartMusicPattern(ev.a);
        sPinMusPlaying = true; sPinMusStopping = false;
        if (ev.b > 0) {
          sPinMusGain = 0.0f; sPinMusGainTarget = 1.0f;
          const float n = (float)ev.b * (float)PIN_AUD_SR / 1000.0f;
          sPinMusFadeStep = 1.0f / (n > 1.0f ? n : 1.0f);
        } else {
          sPinMusGain = 1.0f; sPinMusGainTarget = 1.0f; sPinMusFadeStep = 0.0f;
        }
      }
    }
  }
}
static inline float pinAudVoiceSample(PinAudVoice *v) {
  if (!v->active) return 0.0f;
  if (v->notePos >= v->noteSamples) {
    if (v->noteIdx >= 31) { v->active = false; return 0.0f; }
    v->prevPitch = v->pitch; v->prevVol = v->vol;
    pinAudLoadNote(v, v->sfx, (uint8_t)(v->noteIdx + 1));
  }
  const float t = (float)v->notePos / (float)v->noteSamples;
  float pitch = (float)v->pitch;
  float vol = (float)v->vol;
  float freqScale = 1.0f;
  switch (v->eff) {
    case 1:   // slide
      pitch = (float)v->prevPitch + ((float)v->pitch - (float)v->prevPitch) * t;
      vol = (float)v->prevVol + ((float)v->vol - (float)v->prevVol) * t;
      break;
    case 2: { // vibrato
      const float cyc = (float)v->notePos * (8.0f / (float)PIN_AUD_SR);
      pitch += 0.25f * sinf(cyc * 2.0f * PIN_PI_F);
      break;
    }
    case 3:   // drop
      freqScale = 1.0f - t;
      break;
    case 4:   // fade in
      vol = vol * t;
      break;
    case 5:   // fade out
      vol = vol * (1.0f - t);
      break;
    default: break;
  }
  float out = 0.0f;
  if (vol > 0.0001f) {
    if (v->wf == 6) { // noise
      uint32_t x = v->noise;
      x ^= x << 13; x ^= x >> 17; x ^= x << 5;
      v->noise = x;
      out = (float)((int32_t)x) * (1.0f / 2147483648.0f);
    } else {
      const float f = pinAudFreqAt(pitch) * freqScale;
      const float p = v->phase;
      switch (v->wf) {
        case 0: // triangle
          out = (p < 0.5f) ? (p * 4.0f - 1.0f) : (3.0f - p * 4.0f);
          break;
        case 1: // tilted saw (approximation)
          out = (p < 0.85f) ? (2.35f * p - 1.0f) : (2.0f - 6.0f * p);
          break;
        case 2: // saw
          out = 2.0f * p - 1.0f;
          break;
        case 3: // square
          out = (p < 0.5f) ? 1.0f : -1.0f;
          break;
        case 4: // pulse (1/3 duty)
          out = (p < (1.0f / 3.0f)) ? 1.0f : -1.0f;
          break;
        case 5: // organ
          if (p < 0.25f) out = 1.0f - 8.0f * p;
          else if (p < 0.5f) out = -1.0f + 6.0f * (p - 0.25f);
          else if (p < 0.75f) out = 0.5f - 6.0f * (p - 0.5f);
          else out = -1.0f + 8.0f * (p - 0.75f);
          break;
        case 7: { // phaser / ringing sine approximation
          const float a = p * 2.0f * PIN_PI_F;
          out = sinf(a + 0.6f * sinf(2.0f * a));
          break;
        }
        default: out = 0.0f; break;
      }
      v->phase = p + f * (1.0f / (float)PIN_AUD_SR);
      if (v->phase >= 1.0f) v->phase -= floorf(v->phase);
    }
    out *= vol * (1.0f / 7.0f);
  }
  v->notePos++;
  return out;
}
static void pinAudioRenderBlock(int16_t *stereo, int frames, float masterGain) {
  pinAudDrainEvents();
  for (int n = 0; n < frames; n++) {
    if (sPinMusPlaying && sPinMusGain != sPinMusGainTarget) {
      if (sPinMusGain < sPinMusGainTarget) {
        sPinMusGain += sPinMusFadeStep;
        if (sPinMusGain > sPinMusGainTarget) sPinMusGain = sPinMusGainTarget;
      } else {
        sPinMusGain -= sPinMusFadeStep;
        if (sPinMusGain < sPinMusGainTarget) sPinMusGain = sPinMusGainTarget;
      }
      if (sPinMusStopping && sPinMusGain <= 0.0001f) {
        pinAudStopMusicVoices();
        sPinMusGain = 0.0f; sPinMusStopping = false; sPinMusPlaying = false;
      }
    }
    float mix = 0.0f;
    if (sPinMusPlaying) {
      for (int i = 0; i < 4; i++) if (sPinMus[i].active) mix += pinAudVoiceSample(&sPinMus[i]) * sPinMusGain;
      sPinPatternPos++;
      if (sPinPatternPos >= sPinPatternLen) {
        const uint8_t flags = PIN_MUSIC_FLAGS[sPinMusPattern];
        if (flags & 4) {
          pinAudStopMusicVoices();
          sPinMusPlaying = false; sPinMusStopping = false;
          sPinMusGain = 0.0f; sPinMusGainTarget = 0.0f;
        } else {
          uint8_t np;
          if (flags & 2) {
            int i = (int)sPinMusPattern;
            while (i > 0 && !(PIN_MUSIC_FLAGS[i] & 1)) i--;
            np = (uint8_t)i;
          } else {
            np = (uint8_t)(sPinMusPattern + 1U);
            if (np >= PIN_MUSIC_COUNT) np = 0;
          }
          pinAudStartMusicPattern(np);
        }
      }
    }
    for (int i = 0; i < PIN_AUD_SFX_VOICES; i++) if (sPinSfx[i].active) mix += pinAudVoiceSample(&sPinSfx[i]);
    mix *= masterGain;
    int v = (int)(mix * 4800.0f);
    if (v > 12000) v = 12000 + (v - 12000) / 4;
    else if (v < -12000) v = -12000 + (v + 12000) / 4;
    if (v > 16000) v = 16000; else if (v < -16000) v = -16000;
    if (speakerMuted) v = 0;
    const uint32_t av = (uint32_t)(v < 0 ? -v : v);
    if (av > sPinAudPeak) sPinAudPeak = av;
    stereo[2 * n] = (int16_t)v;
    stereo[2 * n + 1] = (int16_t)v;
  }
}
static void pinAudioServiceRun() {
  sPinAudRunning = true;
  i2s_chan_handle_t tx = nullptr;
  bool ready = false;
  while (sPinAudWanted) {
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    if (i2s_new_channel(&cc, &tx, nullptr) != ESP_OK) { tx = nullptr; delay(25); continue; }
    i2s_std_config_t sc = {};
    sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(PIN_AUD_SR);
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
    Serial.printf("[pin] audio start 48k stereo (heap int=%u psram=%u)\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    static int16_t out[PIN_AUD_CHUNK * 2];
    uint32_t blocks = 0;
    for (int bi = 0; bi < 2 && sPinAudWanted; bi++) {
      pinAudioRenderBlock(out, PIN_AUD_CHUNK, (float)(bi + 1) * 0.5f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sPinAudErr++;
      blocks++;
    }
    while (sPinAudWanted) {
      pinAudioRenderBlock(out, PIN_AUD_CHUNK, 1.0f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sPinAudErr++;
      blocks++;
    }
    for (int bi = 0; bi < 3; bi++) {
      pinAudioRenderBlock(out, PIN_AUD_CHUNK, 1.0f - (float)(bi + 1) / 3.0f);
      size_t done = 0;
      i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
      blocks++;
    }
    memset(out, 0, sizeof(out));
    size_t done = 0;
    i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
    delay(15);
    sPinAudBlocks = blocks;
    Serial.printf("[pin] audio stop blocks=%u peak=%u err=%u ev=%u\n",
                  (unsigned)sPinAudBlocks, (unsigned)sPinAudPeak, (unsigned)sPinAudErr, (unsigned)sPinAudEvents);
    gpio_set_level((gpio_num_t)PA, 0);
  }
  if (tx) {
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
    tx = nullptr;
  }
  sPinAudRunning = false;
}
static void pinAudioEngineStart(void) {
  if (!sPinFreqReady) {
    for (int i = 0; i < 64; i++) sPinFreq[i] = 65.40639f * exp2f((float)i / 12.0f);
    sPinFreqReady = true;
  }
  uint32_t waitMs = 0;
  while ((sPinAudRunning || sBasAudRunning) && waitMs < 150) { delay(1); waitMs++; }
  portENTER_CRITICAL(&mux);
  sPinEvHead = 0; sPinEvTail = 0;
  portEXIT_CRITICAL(&mux);
  memset(sPinMus, 0, sizeof(sPinMus));
  memset(sPinSfx, 0, sizeof(sPinSfx));
  sPinMusPlaying = false; sPinMusStopping = false;
  sPinMusGain = 1.0f; sPinMusGainTarget = 1.0f; sPinMusFadeStep = 0.0f;
  sPinAudBlocks = 0; sPinAudPeak = 0; sPinAudErr = 0; sPinAudEvents = 0;
  sPinSfxNext = 0;
  sPinAudWanted = true;
  beepKickBasAudio();   // same sentinel wakes beep task to switch to 48k game audio
}
static void pinAudioEngineStop(void) { sPinAudWanted = false; }
static bool pinAudioWanted(void) { return sPinAudWanted; }
static void pinAudioTriggerSfx(uint8_t id) {
  if (id < PIN_SFX_COUNT) pinAudPushEvent(1, id, 0);
}
static void pinAudioMusic(int pattern, uint16_t fadeMs) {
  if (pattern < 0) pinAudPushEvent(2, 0xFF, fadeMs);
  else pinAudPushEvent(2, (uint8_t)pattern, fadeMs);
}
static void pinSfx(int id) { if (id >= 0) pinAudioTriggerSfx((uint8_t)id); }

#define PIN_FRAME (1.0f / 60.0f)
static inline float pinTime() { return pinTimeSec; }

// input state (filled by pinReadInputs)
static bool pinBtn[6] = {false, false, false, false, false, false};
static bool pinBtnp2 = false;

// background color tables (bg_colors_tables from code.lua)
#define PIN_BG_COUNT 20
static const uint8_t kPinBgCol0[] = {0,5,4};
static const uint8_t kPinBgCol1[] = {1,5,13};
static const uint8_t kPinBgCol2[] = {0,12,13};
static const uint8_t kPinBgCol3[] = {0,11,3};
static const uint8_t kPinBgCol4[] = {0,8};
static const uint8_t kPinBgCol5[] = {0,5,6,7};
static const uint8_t kPinBgCol6[] = {0,1,13,12};
static const uint8_t kPinBgCol7[] = {0,0,0,0,12,13,7};
static const uint8_t kPinBgCol8[] = {6,7,8,9,10,11,12,13,14};
static const uint8_t kPinBgCol9[] = {0,8,9,10,7,10,9,8};
static const uint8_t kPinBgCol10[] = {0,5,6,7};
static const uint8_t kPinBgCol11[] = {8,9,10,11,12,13,14};
static const uint8_t kPinBgCol12[] = {0,9,10,7,10,9};
static const uint8_t kPinBgCol13[] = {0,7,6};
static const uint8_t kPinBgCol14[] = {0,1,2,12,13,8};
static const uint8_t kPinBgCol15[] = {0,1,2,2,8,8,3,3,11,11};
static const uint8_t kPinBgCol16[] = {9,10,11,12};
static const uint8_t kPinBgCol17[] = {0,1,2,3};
static const uint8_t kPinBgCol18[] = {0,1,3,2};
static const uint8_t kPinBgCol19[] = {0,8};
static const uint8_t *const kPinBgColors[PIN_BG_COUNT] = {
  kPinBgCol0, kPinBgCol1, kPinBgCol2, kPinBgCol3, kPinBgCol4,
  kPinBgCol5, kPinBgCol6, kPinBgCol7, kPinBgCol8, kPinBgCol9,
  kPinBgCol10, kPinBgCol11, kPinBgCol12, kPinBgCol13, kPinBgCol14,
  kPinBgCol15, kPinBgCol16, kPinBgCol17, kPinBgCol18, kPinBgCol19
};
static const uint8_t kPinBgColorLen[PIN_BG_COUNT] = {
  3, 3, 3, 3, 2, 4, 4, 7, 9, 8, 4, 7, 6, 3, 6, 10, 4, 4, 4, 2
};

// ---------------------------------------------------------------------------
// Forward declarations within game logic
// ---------------------------------------------------------------------------
static void pinPlayerReset();
static void pinPlayerBounceBall(float nx, float ny);
static void pinPlayerUpdate();
static void pinPlayerDraw();
static void pinPickupsReset();
static void pinPickupsSpawn(float x, float y, float ap, int circleIdx);
static void pinPickupsUpdate();
static void pinPickupsDraw();
static void pinPartsReset();
static void pinPartsSpawn(float t, float x, float y, float vx, float vy, float g, float d, float s, float ds, int c, int bc, int f);
static void pinPartsUpdate();
static void pinPartsDraw();
static void pinExplosionsSpawn(float px, float py, float t, float intensity, float s, float ds, int count, int c, int bc);
static void pinExplosionsSpawnUniform(float px, float py, float t, float intensity, float s, float ds, int count, int c, int bc);
static void pinScreenshake(float maxRadius, float time);
static void pinUpdateScreenEffects();
static void pinMatMul(const float *a, const float *b, float *out);
static void pinMatScale(float s, float *m);
static void pinMatRot(float a, float *m);
static void pinMatTrans(float tx, float ty, float *m);
static void pinTransform(float vx, float vy, const float *m, float *ox, float *oy);
static void pinCamUpdate();
static int pinCirclesFindClosest(float x, float y, float r);
static void pinCircleAddObstacle(PinCircle &c);
static void pinCircleAddBoss(PinCircle &c);
static bool pinCirclesAdd(float x, float y, float r, int idx, PinCircle &out);
static void pinCirclesNewLevel();
static void pinCirclesNewTitleLevel();
static bool pinCirclesCheckCollision(PinPlayer *ent, float *outNx, float *outNy, float *outMag);
static bool pinCirclesCheckObstacles(PinPlayer *ent, float *outNx, float *outNy);
static bool pinIsExitActive();
static int pinClosestObjective();
static void pinCirclesUpdate();
static void pinCirclesDraw();
static void pinGameLoad();
static bool pinGameSave();
static void pinUiUpdate();
static void pinTimeToText(float time, char *buf, int bufSize);
static void pinUiDraw();
static void pinBackgroundDraw();
static void pinDrawFrame();
static void pinUpdateStep();
static void pinReadInputs();
static void pinBoot();
static void pinInitOnce();
static void pinTouchPollHardware(unsigned long now);
static void pinPowerExitPoll();
static void pinImuInit();
static void pinImuTick(unsigned long nowMs);
static void pinRecalcImuStates();
static void pinPresent();
static void pinStreamFillRow(uint16_t *dstSwapped, int py, int w, void *ctx);
static void pinOnTouchDown(int lx, int ly);
static void pinOnTouchUp();

// ---------------------------------------------------------------------------
// Particles (parts)
// ---------------------------------------------------------------------------
static int pinNextIndex(int i, int count) {
  i++;
  if (i > count) i = 1;
  return i;
}
static void pinPartsReset() {
  for (int i = 1; i <= PIN_PART_COUNT; i++) gPinParts[i].t = 0.0f;
}
static void pinPartsSpawn(float t, float x, float y, float vx, float vy, float g, float d, float s, float ds, int c, int bc, int f) {
  pinPartsNext = pinNextIndex(pinPartsNext, PIN_PART_COUNT);
  PinPart &p = gPinParts[pinPartsNext];
  p.t = t; p.x = x; p.y = y; p.vx = vx; p.vy = vy;
  p.g = g; p.d = d; p.s = s; p.ds = ds;
  p.c = (uint8_t)c; p.bc = (uint8_t)bc; p.f = (uint8_t)f;
}
static void pinPartsUpdate() {
  pinPartsBlink += PIN_FRAME;
  for (int i = 1; i <= PIN_PART_COUNT; i++) {
    PinPart &p = gPinParts[i];
    if (p.t > 0.0f) {
      p.t -= PIN_FRAME;
      p.vx *= p.d;
      p.vy *= p.d;
      p.x += p.vx;
      p.y += p.vy;
      p.s = pinMaxF(0.0f, p.s + p.ds);
      if (p.s <= 0.0f) p.t = 0.0f;
      if ((p.f & 0x02) == 0x02) {
        if (pinMod(pinPartsBlink, 0.2f) > 0.1f) {
          const uint8_t tc = p.c; p.c = p.bc; p.bc = tc;
        }
      }
      p.vy += p.g;
    }
  }
}
static void pinPartDraw(const PinPart &p, float o, int c) {
  const float s = p.s + o;
  if (s <= 1.0f) pinPset(p.x, p.y, c);
  else pinCircfill(p.x, p.y, s - 1.0f, c);
}
static void pinPartsDraw() {
  for (int i = 1; i <= PIN_PART_COUNT; i++) {
    const PinPart &p = gPinParts[i];
    if (p.t > 0.0f) {
      if ((p.f & 0x04) != 0x04) pinPartDraw(p, 1.0f, p.bc);
    }
  }
  for (int i = 1; i <= PIN_PART_COUNT; i++) {
    const PinPart &p = gPinParts[i];
    if (p.t > 0.0f) pinPartDraw(p, 0.0f, p.c);
  }
}
static void pinExplosionsSpawn(float px, float py, float t, float intensity, float s, float ds, int count, int c, int bc) {
  for (int i = 1; i <= count; i++) {
    const float an = pinRnd();
    const float ra = intensity + pinRnd(intensity);
    const float vx = ra * pinCos(an), vy = ra * pinSin(an);
    pinPartsSpawn(t, px, py, vx, vy, 0.0f, 0.9f, s, ds, c, bc, 0x04);
  }
}
static void pinExplosionsSpawnUniform(float px, float py, float t, float intensity, float s, float ds, int count, int c, int bc) {
  float an = 0.0f;
  for (int i = 1; i <= count; i++) {
    const float ra = intensity;
    const float vx = ra * pinCos(an), vy = ra * pinSin(an);
    pinPartsSpawn(t, px, py, vx, vy, 0.0f, 0.8f, s, ds, c, bc, 0x02);
    an += 1.0f / (float)count;
  }
}

// ---------------------------------------------------------------------------
// Screen shake / effects
// ---------------------------------------------------------------------------
static void pinScreenshake(float maxRadius, float time) {
  pinShakeMaxRadius = maxRadius;
  pinShakeTime = time;
}
static void pinUpdateScreenEffects() {
  pinShakeTime = pinMaxF(0.0f, pinShakeTime - PIN_FRAME);
  if (pinShakeTime > 0.0f) {
    const float a = pinRnd();
    pinShakeX = pinShakeMaxRadius * pinCos(a);
    pinShakeY = pinShakeMaxRadius * pinSin(a);
  } else {
    pinShakeX = 0.0f; pinShakeY = 0.0f;
  }
}

// ---------------------------------------------------------------------------
// 3x3 matrices / camera
// ---------------------------------------------------------------------------
static void pinMatMul(const float *a, const float *b, float *out) {
  float r[9];
  r[0] = a[0]*b[0] + a[1]*b[3] + a[2]*b[6];
  r[1] = a[0]*b[1] + a[1]*b[4] + a[2]*b[7];
  r[2] = a[0]*b[2] + a[1]*b[5] + a[2]*b[8];
  r[3] = a[3]*b[0] + a[4]*b[3] + a[5]*b[6];
  r[4] = a[3]*b[1] + a[4]*b[4] + a[5]*b[7];
  r[5] = a[3]*b[2] + a[4]*b[5] + a[5]*b[8];
  r[6] = a[6]*b[0] + a[7]*b[3] + a[8]*b[6];
  r[7] = a[6]*b[1] + a[7]*b[4] + a[8]*b[7];
  r[8] = a[6]*b[2] + a[7]*b[5] + a[8]*b[8];
  memcpy(out, r, sizeof(r));
}
static void pinMatScale(float s, float *m) {
  m[0] = s; m[1] = 0; m[2] = 0;
  m[3] = 0; m[4] = s; m[5] = 0;
  m[6] = 0; m[7] = 0; m[8] = 1;
}
static void pinMatRot(float a, float *m) {
  const float sa = pinSin(a), ca = pinCos(a);
  m[0] = ca; m[1] = -sa; m[2] = 0;
  m[3] = sa; m[4] = ca;  m[5] = 0;
  m[6] = 0;  m[7] = 0;   m[8] = 1;
}
static void pinMatTrans(float tx, float ty, float *m) {
  m[0] = 1; m[1] = 0; m[2] = tx;
  m[3] = 0; m[4] = 1; m[5] = ty;
  m[6] = 0; m[7] = 0; m[8] = 1;
}
static void pinTransform(float vx, float vy, const float *m, float *ox, float *oy) {
  *ox = m[0] * vx + m[1] * vy + m[2];
  *oy = m[3] * vx + m[4] * vy + m[5];
}
static void pinCamUpdate() {
  pinCamVA *= 0.9f;
  if (pinAbsF(pinCamVA) <= 0.0002f) pinCamVA = 0.0f;
  if (pinBtn[0]) pinCamVA += pinCamAA;
  if (pinBtn[1]) pinCamVA -= pinCamAA;
  if (pinCamVA > 0.005f) pinCamVA = 0.005f;
  if (pinCamVA < -0.005f) pinCamVA = -0.005f;
  pinCamA += pinCamVA;

  const PinCircle &cur = gPinCircles[pinCurrentCircle];
  if (pinLevelT < 1.0f) {
    if (pinAbsF(pinPlayer.x - pinCamX) > 2.0f || pinAbsF(pinPlayer.y - pinCamY) > 2.0f) {
      pinCamX += 0.1f * (-pinPlayer.x - pinCamX);
      pinCamY += 0.1f * (-pinPlayer.y - pinCamY);
    }
  } else {
    if (pinAbsF(cur.x - pinCamX) > 2.0f || pinAbsF(cur.y - pinCamY) > 2.0f) {
      pinCamX += 0.1f * (-cur.x - pinCamX);
      pinCamY += 0.1f * (-cur.y - pinCamY);
    }
  }
  const float cc_scale = (3.5f - cur.r / 16.0f) / pinCamTransS;
  if (pinAbsF(cc_scale - pinCamS) > 0.1f) pinCamS += 0.1f * (cc_scale - pinCamS);

  float mA[9], mB[9];
  pinMatRot(pinCamA, mA);
  pinMatTrans(pinCamX, pinCamY, mB);
  pinMatMul(mA, mB, mA);          // rot * trans
  pinMatScale(pinCamS, mB);
  pinMatMul(mB, mA, pinCamMat);   // scale * (rot * trans)
}

// ---------------------------------------------------------------------------
// Player
// ---------------------------------------------------------------------------
static void pinPlayerReset() {
  pinPlayer.radius = 3.0f;
  pinPlayer.lx = pinPlayer.ly = 0.0f;
  pinPlayer.x = pinPlayer.y = 0.0f;
  pinPlayer.vx = pinPlayer.vy = 0.0f;
  pinPlayerT = 0.0f;
  pinPlayerFlash = 0.0f;
}
static void pinPlayerBounceBall(float nx, float ny) {
  const float pvx = pinPlayer.vx, pvy = pinPlayer.vy;
  const float d = pinPlayer.vx * nx + pinPlayer.vy * ny;
  if (d <= 0.0f) {
    const float vnx = -d * nx, vny = -d * ny;
    const float tx = pinPlayer.vx + vnx, ty = pinPlayer.vy + vny;
    pinPlayer.vx = 0.8f * vnx + tx;
    pinPlayer.vy = 0.8f * vny + ty;
  }
  float vnx, vny, m;
  pinNormalize(pinPlayer.vx, pinPlayer.vy, &vnx, &vny, &m);
  if (pinPlayer.vx * pvx < -0.25f || pinPlayer.vy * pvy < -0.25f) {
    pinPlayerFlash = 0.1f;
    float px, py;
    pinTransform(pinPlayer.x, pinPlayer.y, pinCamMat, &px, &py);
    pinExplosionsSpawn(px, py, 0.4f * m, pinMinF(3.0f, 2.0f * m), pinMinF(3.0f, 2.0f * m), -0.1f, 12, 10, 9);
    pinScreenshake(pinMinF(3.0f, 2.0f * m), pinMinF(0.15f, 0.05f * m));
    if (m > 2.5f) pinSfx(0);
    else if (m > 2.0f) pinSfx(1);
    else if (m > 1.5f) pinSfx(2);
    else if (m > 1.0f) pinSfx(3);
  }
}
static void pinPlayerUpdate() {
  if (pinLevelT < 1.0f) return;
  pinPlayerT += PIN_FRAME;
  pinPlayerFlash = pinMaxF(0.0f, pinPlayerFlash - PIN_FRAME);
  const float cam_ax = pinCos(-pinCamA - 0.25f);
  const float cam_ay = pinSin(-pinCamA - 0.25f);
  float drop_mag = 0.05f;
  if (pinBtn[3] || pinBtn[4] || pinBtn[5]) drop_mag = 0.2f;
  float player_max_speed = 3.0f;
  if (pinLevelFinished && !pinIsTitleLevel) {
    const PinCircle &g = gPinCircles[pinGoalCircle];
    float nx, ny, m;
    pinNormalize(g.x - pinPlayer.x, g.y - pinPlayer.y, &nx, &ny, &m);
    pinPlayer.vx += nx * 0.1f;
    pinPlayer.vy += ny * 0.1f;
    player_max_speed = 1.0f;
  } else {
    pinPlayer.vx += drop_mag * cam_ax;
    pinPlayer.vy += drop_mag * cam_ay;
    player_max_speed = 3.0f;
  }
  float pvnx, pvny, m;
  pinNormalize(pinPlayer.vx, pinPlayer.vy, &pvnx, &pvny, &m);
  if (m > player_max_speed) {
    m = player_max_speed;
    pinPlayer.vx = m * pvnx;
    pinPlayer.vy = m * pvny;
  }
  pinPlayer.lx = pinPlayer.x; pinPlayer.ly = pinPlayer.y;
  pinPlayer.x += pinPlayer.vx;
  pinPlayer.y += pinPlayer.vy;

  float nx = 0.0f, ny = 0.0f, mag = 0.0f;
  const bool player_onground = pinCirclesCheckCollision(&pinPlayer, &nx, &ny, &mag);
  if (player_onground) {
    pinPlayerBounceBall(nx, ny);
    pinNormalize(pinPlayer.vx, pinPlayer.vy, &pvnx, &pvny, &m);
    if (m > 0.5f) pinSfx(5);
    else pinSfx(-2);
  } else {
    pinSfx(-2);
  }

  float onx = 0.0f, ony = 0.0f;
  const bool player_onobstacle = pinCirclesCheckObstacles(&pinPlayer, &onx, &ony);
  if (player_onobstacle) {
    PinCircle &cur = gPinCircles[pinCurrentCircle];
    if (cur.is_bumper) {
      cur.bumped_t = 0.2f;
      pinPlayerBounceBall(-1.5f * onx, -1.5f * ony);
      if (cur.boss_damaged_t > 0.0f) pinSfx(9);
      else pinSfx(8);
    } else {
      pinPlayerBounceBall(-onx, -ony);
    }
  }

  if (pinCurrentCircle == pinGoalCircle) {
    const bool exit_active = pinIsExitActive();
    if (exit_active) {
      PinCircle &cur = gPinCircles[pinCurrentCircle];
      const float mm = pinMag(pinPlayer.x - cur.x, pinPlayer.y - cur.y);
      if (!pinLevelFinished && mm > 0.0f && mm < cur.r / 2.0f) {
        pinLevelFinished = true;
        pinLevelFinishedT = 0.0f;
        if (!pinIsTitleLevel) pinSfx(11);
        pinGameFinished = (!pinIsTitleLevel) && pinLevelFinished && (pinCurrentLevel == 20);
        Serial.printf("[pin] level finished lv=%d title=%d gameFin=%d\n",
                      pinCurrentLevel, (int)pinIsTitleLevel, (int)pinGameFinished);
      }
    }
  }
}
static void pinPlayerDraw() {
  if (pinLevelT < 1.0f) return;
  float px, py;
  pinTransform(pinPlayer.x, pinPlayer.y, pinCamMat, &px, &py);
  const float psize = pinPlayer.radius * pinCamS;
  pinCircfill(px, py, psize, pinPlayerFlash > 0.0f ? 10 : 5);
  pinCircfill(px, py, psize - 1.0f, 6);
  pinCircfill(px + psize / 4.0f, py - psize / 4.0f, 1.0f, 7);
}

// ---------------------------------------------------------------------------
// Circles (level geometry)
// ---------------------------------------------------------------------------
static int pinCirclesFindClosest(float x, float y, float r) {
  int closest = -1;
  float closestDistance = pinLevelRadius;
  for (int i = 0; i < pinCircleCount; i++) {
    const PinCircle &v = gPinCircles[i];
    float nx, ny, m;
    pinNormalize(v.x - x, v.y - y, &nx, &ny, &m);
    const float distance = m - v.r - r;
    if (distance < closestDistance) {
      closestDistance = distance;
      closest = i;
    }
  }
  return closest;
}
static void pinCircleAddObstacle(PinCircle &c) {
  const float max_obstacle_count = pinMinF(8.0f, 0.5f + (float)pinCurrentLevel / 2.0f);
  const float max_moving_chance = pinMaxF(0.0f, 0.8f * (float)pinCurrentLevel / 20.0f);
  const float max_bumper_chance = pinMaxF(0.0f, 0.6f * (float)pinCurrentLevel / 20.0f);
  // (原版 is_expanding 也使用 max_bumper_chance，忠实保留)
  c.obstacle_count = (int)pinFloorF(pinRnd(max_obstacle_count));
  c.is_moving = pinRnd() < max_moving_chance;
  c.is_bumper = pinRnd() < max_bumper_chance;
  c.is_expanding = pinRnd() < max_bumper_chance;
  const float rbr = pinRnd(0.4f);
  if (c.obstacle_count > 0) c.base_obstacle_r = (0.3f + rbr) * c.r / (float)c.obstacle_count;
  else { c.base_obstacle_r = 0.0f; }
  c.obstacle_r = c.base_obstacle_r;
  const bool single_static = (!c.is_moving) && (c.obstacle_count == 1);
  float a = 0.0f;
  for (int i = 1; i <= c.obstacle_count; i++) {
    const float ca = c.ot + a;
    const float rr = single_static ? 0.0f : c.r / 3.0f;
    c.mx[i - 1] = rr * pinCos(ca);
    c.my[i - 1] = rr * pinSin(ca);
    const float rc = single_static ? 0.0f : (c.r / 3.0f) * pinCamS;
    c.dx[i - 1] = rc * pinCos(ca + pinCamA);
    c.dy[i - 1] = rc * pinSin(ca + pinCamA);
    a += 1.0f / (float)c.obstacle_count;
  }
}
static void pinCircleAddBoss(PinCircle &c) {
  c.obstacle_count = pinBossLevel;
  c.is_moving = 1;
  c.is_bumper = 1;
  c.is_boss = 1;
  c.is_expanding = 1;
  c.base_obstacle_r = 0.8f * c.r / (float)c.obstacle_count;
  c.obstacle_r = c.base_obstacle_r;
  const bool single_static = false;
  float a = 0.0f;
  for (int i = 1; i <= c.obstacle_count; i++) {
    const float ca = c.ot + a;
    const float rr = single_static ? 0.0f : c.r / 3.0f;
    c.mx[i - 1] = rr * pinCos(ca);
    c.my[i - 1] = rr * pinSin(ca);
    const float rc = single_static ? 0.0f : (c.r / 3.0f) * pinCamS;
    c.dx[i - 1] = rc * pinCos(ca + pinCamA);
    c.dy[i - 1] = rc * pinSin(ca + pinCamA);
    a += 1.0f / (float)c.obstacle_count;
  }
}
static bool pinCirclesAdd(float x, float y, float r, int idx, PinCircle &out) {
  if (pinCircleCount > 0) {
    int lastClosest = -1;
    int closest = pinCirclesFindClosest(x, y, r);
    int iter = 0;
    while (lastClosest != closest && iter < 20) {
      const PinCircle &cc = gPinCircles[closest];
      float nx, ny, m;
      pinNormalize(cc.x - x, cc.y - y, &nx, &ny, &m);
      const float distance = cc.r + r - 4.0f - pinRnd(2.0f);
      x = cc.x - nx * distance;
      y = cc.y - ny * distance;
      lastClosest = closest;
      closest = pinCirclesFindClosest(x, y, r);
      iter++;
    }
    if (iter >= 20) return false;
  }
  memset(&out, 0, sizeof(out));
  out.x = x; out.y = y; out.r = r; out.i = idx;
  out.last_circle = -1;
  out.obstacle_count = 0;
  out.obstacle_r = 0.0f;
  out.base_obstacle_r = 0.0f;
  out.boss_damaged_t = 0.0f;
  out.bumped_t = 0.0f;
  out.ot = (float)idx / 8.0f;
  if (!pinIsBossLevel) pinCircleAddObstacle(out);
  return true;
}
static void pinCirclesNewLevel() {
  pinPlayerReset();
  pinPickupsReset();
  pinSrand((float)pinNewGamePlus + (float)pinCurrentLevel / 100.0f);
  pinCircleCount = 0;
  pinLevelRadius = 1024.0f;
  pinIsBossLevel = (pinCurrentLevel % 5) == 0;
  if (pinIsBossLevel) {
    pinBossLevel = pinCurrentLevel / 5;
    pinMaxBossHealth = 20 + pinBossLevel * 20;
    pinBossHealth = pinMaxBossHealth;
  }
  PinCircle tmp;
  pinCirclesAdd(0.0f, 0.0f, 16.0f, 0, tmp);
  tmp.obstacle_count = 0;
  gPinCircles[0] = tmp;
  pinCircleCount = 1;
  pinStartCircle = 0;
  gPinCircles[0].last_circle = -1;
  int lastCircle = 0;
  const int n = 10 + pinCurrentLevel;
  for (int i = 1; i <= n; i++) {
    bool ok = false;
    while (!ok) {
      const float a = pinRnd();
      const float r = pinRnd(pinLevelRadius);
      const float rr = 16.0f + pinRnd(24.0f);
      ok = pinCirclesAdd(r * pinCos(a), r * pinSin(a), rr, i, tmp);
    }
    const int ci = pinCircleCount;
    if (!pinIsBossLevel) {
      tmp.pickup_count = 8;
      float ap = 0.0f;
      const float pr = tmp.r - 5.0f;
      for (int k = 1; k <= 8; k++) {
        const float x = tmp.x + pr * pinCos(ap);
        const float y = tmp.y + pr * pinSin(ap);
        pinPickupsSpawn(x, y, ap, ci);
        ap += 1.0f / 8.0f;
      }
    }
    gPinCircles[ci] = tmp;
    pinCircleCount++;
    gPinCircles[ci].last_circle = lastCircle;
    lastCircle = ci;
    const int bgIdx = pinMaxI(1, pinMinI(pinCurrentLevel, PIN_BG_COUNT));
    const uint8_t *colors = kPinBgColors[bgIdx - 1];
    const int cn = kPinBgColorLen[bgIdx - 1];
    const int c = colors[cn - 1];
    const int bc = 5;
    float x, y;
    pinTransform(gPinCircles[ci].x, gPinCircles[ci].y, pinCamMat, &x, &y);
    pinExplosionsSpawn(x, y, 0.5f, 4.0f, 6.0f, -0.2f, 20, c, bc);
  }
  pinPickupsTotal = pinPickupsActiveCount;
  pinCurrentCircle = pinStartCircle;
  pinObjectiveCircle = -1;
  pinGoalCircle = pinCircleCount - 1;
  gPinCircles[pinGoalCircle].obstacle_count = 0;
  gPinCircles[pinGoalCircle].is_bumper = 0;
  gPinCircles[pinGoalCircle].is_moving = 0;
  if (pinIsBossLevel) pinCircleAddBoss(gPinCircles[pinGoalCircle]);
}
static void pinCirclesNewTitleLevel() {
  pinPlayerReset();
  pinPickupsReset();
  pinSrand(0.0f);
  pinCircleCount = 0;
  pinLevelRadius = 1024.0f;
  pinIsTitleLevel = true;
  pinIsBossLevel = false;
  PinCircle tmp;
  pinCirclesAdd(0.0f, 0.0f, 32.0f, 0, tmp);
  tmp.obstacle_count = 0;
  gPinCircles[0] = tmp;
  pinCircleCount = 1;
  pinStartCircle = 0;
  gPinCircles[0].last_circle = -1;
  pinPickupsTotal = 0;
  pinCurrentCircle = 0;
  pinGoalCircle = 0;
}
static bool pinCirclesCheckCollision(PinPlayer *ent, float *outNx, float *outNy, float *outMag) {
  int inside = -1;
  for (int i = 0; i < pinCircleCount; i++) {
    const PinCircle &c = gPinCircles[i];
    const float dx = ent->x - c.x, dy = ent->y - c.y;
    const float m = pinMag(dx, dy);
    if (m > 0.0f && m < c.r) {
      if (inside >= 0) {
        *outNx = 0.0f; *outNy = 0.0f; *outMag = 0.0f;
        return false;
      }
      inside = i;
    }
  }
  if (inside >= 0) pinCurrentCircle = inside;
  const PinCircle &cur = gPinCircles[pinCurrentCircle];
  const float cx = cur.x, cy = cur.y;
  const float dx = cx - ent->x, dy = cy - ent->y;
  float nx, ny, m;
  pinNormalize(dx, dy, &nx, &ny, &m);
  if (m > cur.r - pinPlayer.radius) {
    m = cur.r - pinPlayer.radius;
    ent->x = cx - nx * m;
    ent->y = cy - ny * m;
    *outNx = nx; *outNy = ny; *outMag = m;
    return true;
  }
  *outNx = 0.0f; *outNy = 0.0f; *outMag = 0.0f;
  return false;
}
static bool pinCirclesCheckObstacles(PinPlayer *ent, float *outNx, float *outNy) {
  bool hit = false;
  float anx = 0.0f, any = 0.0f;
  if (pinIsBossLevel && pinBossHealth <= 0) {
    *outNx = 0.0f; *outNy = 0.0f;
    return false;
  }
  PinCircle &cur = gPinCircles[pinCurrentCircle];
  for (int i = 1; i <= cur.obstacle_count; i++) {
    const float cx = cur.x + cur.mx[i - 1];
    const float cy = cur.y + cur.my[i - 1];
    const float dx = cx - ent->x, dy = cy - ent->y;
    float nx, ny, mag;
    pinNormalize(dx, dy, &nx, &ny, &mag);
    if (mag < cur.obstacle_r + pinPlayer.radius) {
      mag = cur.obstacle_r + pinPlayer.radius;
      ent->x = cx - nx * mag;
      ent->y = cy - ny * mag;
      anx += nx; any += ny; hit = true;
      if (pinIsBossLevel && i == 1) {
        cur.boss_damaged_t = 0.2f;
        cur.obstacle_r -= (cur.base_obstacle_r / 2.0f) / 10.0f;
        pinArrowDisabledT = 5.0f;
        if (cur.obstacle_r < cur.base_obstacle_r / 2.0f) {
          cur.obstacle_count = 0;
          cur.boss_damaged_done = 1;
          float ex, ey;
          pinTransform(cur.x, cur.y, pinCamMat, &ex, &ey);
          if (cur.last_circle >= 0) {
            cur.is_boss = 0;
            pinCircleAddBoss(gPinCircles[cur.last_circle]);
            pinExplosionsSpawnUniform(ex, ey, 1.0f, 16.0f, 8.0f, -0.2f, 16, 11, 8);
            pinScreenshake(3.0f, 0.2f);
          }
        } else {
          pinBossHealth -= 1;
          float ex, ey;
          pinTransform(cur.x, cur.y, pinCamMat, &ex, &ey);
          if (pinBossHealth <= 0) {
            cur.is_boss = 0;
            pinExplosionsSpawnUniform(ex, ey, 1.0f, 14.0f, 16.0f, -0.3f, 20, 11, 8);
            pinScreenshake(3.0f, 0.2f);
          } else {
            pinExplosionsSpawn(ex, ey, 0.5f, 3.5f, 8.0f, -0.4f, 16, 11, 8);
            pinScreenshake(2.0f, 0.1f);
          }
        }
      }
    }
  }
  if (hit) {
    float nx, ny, m;
    pinNormalize(anx, any, &nx, &ny, &m);
    *outNx = nx; *outNy = ny;
    return true;
  }
  *outNx = 0.0f; *outNy = 0.0f;
  return false;
}
static bool pinIsExitActive() {
  return pinIsBossLevel ? (pinBossHealth <= 0) : (pinPickupsActiveCount <= 0);
}
static int pinClosestObjective() {
  int closest = -1;
  float closestDistance = 1000.0f;
  const PinCircle &cur = gPinCircles[pinCurrentCircle];
  for (int i = 0; i < pinCircleCount; i++) {
    const PinCircle &c = gPinCircles[i];
    if (c.is_boss) return i;
    if (c.pickup_count > 0) {
      const float dx = c.x - cur.x, dy = c.y - cur.y;
      float nx, ny, m;
      pinNormalize(dx, dy, &nx, &ny, &m);
      if (m < closestDistance) {
        closestDistance = m;
        closest = i;
      }
    }
  }
  if (closest < 0) return pinGoalCircle;
  return closest;
}
static void pinCirclesUpdate() {
  pinArrowDisabledT = pinMaxF(0.0f, pinArrowDisabledT - PIN_FRAME);
  pinLevelT = pinMinF(2.0f, pinLevelT + PIN_FRAME);
  if (!pinIsTitleLevel) {
    if (pinLevelT <= 1.0f) {
      if (pinLevelT >= 0.5f) {
        if (pinLevelNextLevel) {
          pinLevelNextLevel = false;
          pinCurrentLevel = pinNextLevel;
          pinCirclesNewLevel();
          pinGameSave();
          Serial.printf("[pin] new level lv=%d ngp=%d circles=%d boss=%d hp=%d/%d pickups=%d\n",
                        pinCurrentLevel, pinNewGamePlus, pinCircleCount, (int)pinIsBossLevel,
                        pinBossHealth, pinMaxBossHealth, pinPickupsTotal);
        }
        pinCamTransS = 1.0f + (1.0f - (pinLevelT - 0.5f) / 0.5f) * 40.0f;
      } else {
        pinCamTransS = 1.0f + (pinLevelT / 0.5f) * 40.0f;
      }
    } else {
      if (pinLevelFinished) pinCamTransS = 2.0f + 1.0f * pinSin(pinTime() * 0.75f);
      else if (pinIsBossLevel) pinCamTransS = 1.2f;
      else pinCamTransS = 1.0f;
    }
  }
  for (int ci = 0; ci < pinCircleCount; ci++) {
    PinCircle &circle = gPinCircles[ci];
    circle.bumped_t = pinMaxF(0.0f, circle.bumped_t - PIN_FRAME);
    circle.boss_damaged_t = pinMaxF(0.0f, circle.boss_damaged_t - PIN_FRAME);
    float a = circle.is_moving ? pinTime() / 10.0f : 0.0f;
    const bool single_static = (!circle.is_moving) && (circle.obstacle_count == 1);
    const float expanding_r = circle.is_expanding ? (circle.r / 6.0f * pinSin(pinTime() / 4.0f)) : 0.0f;
    for (int i = 1; i <= circle.obstacle_count; i++) {
      const float ca = circle.ot + a;
      const float rr = single_static ? 0.0f : circle.r / 3.0f + expanding_r;
      circle.mx[i - 1] = rr * pinCos(ca);
      circle.my[i - 1] = rr * pinSin(ca);
      const float r_cam = rr * pinCamS;
      circle.dx[i - 1] = r_cam * pinCos(ca + pinCamA);
      circle.dy[i - 1] = r_cam * pinSin(ca + pinCamA);
      a += 1.0f / (float)circle.obstacle_count;
    }
  }
  pinObjectiveCircle = pinClosestObjective();
  if (pinObjectiveCircle == pinCurrentCircle) pinArrowDisabledT = 5.0f;
}

// ---------------------------------------------------------------------------
// Pickups
// ---------------------------------------------------------------------------
static void pinPickupsReset() {
  for (int i = 1; i <= PIN_PICKUP_COUNT; i++) gPinPickups[i].active = 0;
  pinPickupsNext = 1;
  pinPickupsActiveCount = 0;
  pinPickupsTotal = 0;
}
static void pinPickupsSpawn(float x, float y, float ap, int circleIdx) {
  if (pinPickupsActiveCount >= PIN_PICKUP_COUNT) return;
  int i = pinPickupsNext;
  while (gPinPickups[i].active) {
    i++;
    if (i > PIN_PICKUP_COUNT) i = 1;
  }
  pinPickupsNext = i;
  pinPickupsActiveCount++;
  PinPickup &pu = gPinPickups[i];
  pu.active = 1; pu.t = ap; pu.x = x; pu.y = y; pu.circle = circleIdx;
}
static void pinPickupsUpdate() {
  for (int i = 1; i <= PIN_PICKUP_COUNT; i++) {
    PinPickup &pu = gPinPickups[i];
    if (!pu.active) continue;
    pu.t += PIN_FRAME;
    if (pinAbsF(pinPlayer.x - pu.x) <= 8.0f && pinAbsF(pinPlayer.y - pu.y) <= 8.0f) {
      gPinCircles[pu.circle].pickup_count -= 1;
      pu.active = 0;
      pinPickupsActiveCount -= 1;
      float pucx, pucy;
      pinTransform(pu.x, pu.y, pinCamMat, &pucx, &pucy);
      pinExplosionsSpawnUniform(pucx, pucy, 0.5f, 4.0f, 6.0f, -0.3f, 8, 11, 8);
      pinArrowDisabledT = 5.0f;
      pinSfx(7);
    }
  }
}
static void pinPickupsDraw() {
  for (int i = 1; i <= PIN_PICKUP_COUNT; i++) {
    const PinPickup &pu = gPinPickups[i];
    if (!pu.active) continue;
    float pux, puy;
    pinTransform(pu.x, pu.y, pinCamMat, &pux, &puy);
    const float s = (2.0f + pinSin(pu.t)) * pinCamS;
    pinCircfill(pux, puy, s + 1.0f, 3);
    pinCircfill(pux, puy, s, 11);
  }
}

// ---------------------------------------------------------------------------
// UI update / text
// ---------------------------------------------------------------------------
static void pinGameLoad() {
  Preferences pr;
  pr.begin("roundgames", true);
  pinGameTime = pr.getFloat("pin_gt", 0.0f);
  pinCurrentLevel = pr.getInt("pin_lvl", 0);
  pinNewGamePlus = pr.getInt("pin_ngp", 0);
  pr.end();
  pinCurrentLevel = pinMaxI(1, pinMinI(pinCurrentLevel, PIN_LEVEL_MAX));
  if (pinNewGamePlus < 0) pinNewGamePlus = 0;
  if (pinGameTime < 0.0f) pinGameTime = 0.0f;
  Serial.printf("[pin] nvs load lvl=%d ngp=%d gt=%.1f\n", pinCurrentLevel, pinNewGamePlus, pinGameTime);
}
static bool pinGameSave() {
  if (pinDebugNoSave) {
    pinGameSaved = 2.0f;
    Serial.printf("[pin] nvs save suppressed (debug reset sandbox) lvl=%d ngp=%d gt=%.1f\n",
                  pinCurrentLevel, pinNewGamePlus, pinGameTime);
    return true;
  }
  Preferences pr;
  pr.begin("roundgames", false);
  const size_t w1 = pr.putFloat("pin_gt", pinGameTime);
  const size_t w2 = pr.putInt("pin_lvl", pinCurrentLevel);
  const size_t w3 = pr.putInt("pin_ngp", pinNewGamePlus);
  pr.end();
  const bool ok = (w1 > 0 && w2 > 0 && w3 > 0);
  pinGameSaved = 2.0f;
  Serial.printf("[pin] nvs save lvl=%d ngp=%d gt=%.1f ok=%d\n", pinCurrentLevel, pinNewGamePlus, pinGameTime, (int)ok);
  return ok;
}
static void pinTimeToText(float time, char *buf, int bufSize) {
  const int hours = (int)pinFloorF(time / 3600.0f);
  const int mins = (int)pinFloorF(pinMod(time / 60.0f, 60.0f));
  const int secs = (int)pinFloorF(pinMod(time, 60.0f));
  const int fsecs = ((int)pinFloorF(pinMod(time, 60.0f) * 10.0f)) % 10;
  if (hours < 0 || hours > 9) { snprintf(buf, bufSize, "8:59:59"); return; }
  char *p = buf;
  if (hours > 0) p += snprintf(p, (size_t)(buf + bufSize - p), "%d:", hours);
  if (mins >= 10 || hours == 0) p += snprintf(p, (size_t)(buf + bufSize - p), "%d", mins);
  else p += snprintf(p, (size_t)(buf + bufSize - p), "0%d", mins);
  if (secs < 10) p += snprintf(p, (size_t)(buf + bufSize - p), ":0%d", secs);
  else p += snprintf(p, (size_t)(buf + bufSize - p), ":%d", secs);
  snprintf(p, (size_t)(buf + bufSize - p), ".%d", fsecs);
}
static void pinUiUpdate() {
  if (pinGameSaved > 0.0f) pinGameSaved -= PIN_FRAME;
  if (pinIsTitleLevel || pinLevelFinished) {
    pinLevelFinishedT += PIN_FRAME;
    if (pinLevelFinishedT > 1.0f && pinBtnp2) {
      if (pinIsTitleLevel) {
        pinIsTitleLevel = false;
        pinNextLevel = pinCurrentLevel;
      } else {
        if (pinGameFinished) {
          pinNewGamePlus += 1;
          pinNextLevel = 1;
          pinGameTime = 0.0f;
        } else {
          pinNextLevel = pinMinI(pinMaxLevel, pinCurrentLevel + 1);
        }
      }
      pinSfx(10);
      pinLevelNextLevel = true;
      pinLevelFinished = false;
      pinGameFinished = false;
      pinLevelT = 0.0f;
      pinArrowDisabledT = 5.0f;
      Serial.printf("[pin] continue next=%d lv=%d ngp=%d title=%d\n",
                    pinNextLevel, pinCurrentLevel, pinNewGamePlus, (int)pinIsTitleLevel);
    }
  }
}
static float pinHudGravityRotRad();
// //：圆屏安全区 HUD（逻辑半径 60，3x 视口裁切后仍可见）
// 顶部 绿点收集/游戏时间/关卡 三项同排成贴顶圆弧（左→中→右，居中对称），
// Boss 血条改为贴底圆弧（与顶部弧对称、占用相同弧长）；上下两段弧按重力方向旋转，
// 体感左右倾或游戏画面旋转时始终保持在玩家视角的最顶/最底部。
static float pinHudRotCos = 1.0f, pinHudRotSin = 0.0f;
static float pinHudLastRotDeg = 0.0f, pinHudLastArcDeg = 0.0f;
// Boss bar debug metrics: box (x0,y0,x1,y1), current fill width, inner max width.
static int pinHudBossX0 = 0, pinHudBossY0 = 0, pinHudBossX1 = 0, pinHudBossY1 = 0;
static int pinHudBossFill = -1, pinHudBossInnerW = 0;

static inline void pinHudSetRot(float ang) {
  pinHudRotCos = cosf(ang);
  pinHudRotSin = sinf(ang);
}

// 将 HUD 局部坐标按重力角旋转后直接写入 PICO-8 帧缓冲（不经过世界相机矩阵）
static inline void pinHudPlotRot(float lx, float ly, int c) {
  const float dx = lx - 63.5f, dy = ly - 63.5f;
  const float rx = 63.5f + dx * pinHudRotCos - dy * pinHudRotSin;
  const float ry = 63.5f + dx * pinHudRotSin + dy * pinHudRotCos;
  const int ix = (int)floorf(rx + 0.5f);
  const int iy = (int)floorf(ry + 0.5f);
  if ((unsigned)ix < (unsigned)PIN_W && (unsigned)iy < (unsigned)PIN_H)
    gPinFb[(size_t)iy * PIN_W + ix] = (uint8_t)(c & 15);
}

// 以 (cx,cy) 为文字可见中心（5 行字高中心）绘制 PICO-8 字体（含 1px 描边可选），按重力角旋转
static void pinHudPrintArc(const char *s, float cx, float cy, int c, int bc) {
  if (!s || !*s) return;
  const int n = (int)strlen(s);
  const int sy = (int)floorf(cy - 2.0f + 0.5f);
  const float sx0 = floorf(cx - (float)(n * 4 - 1) * 0.5f + 0.5f);
  // 先描边再正文，避免相邻字符描边压住笔画
  if (bc >= 0) {
    float sx = sx0;
    for (const char *p = s; *p; p++, sx += 4.0f) {
      const unsigned ch = (unsigned char)*p;
      if (ch < 32 || ch > 127 || ch == ' ') continue;
      const uint8_t *g = PIN_FONT[ch - 32];
      for (int row = 0; row < 8; row++) {
        const uint8_t bits = g[row];
        if (!bits) continue;
        for (int col = 0; col < 8; col++) {
          if ((bits & (1u << col)) == 0) continue;
          const float px = sx + (float)col, py = (float)(sy + row);
          pinHudPlotRot(px - 1.0f, py, bc); pinHudPlotRot(px + 1.0f, py, bc);
          pinHudPlotRot(px, py - 1.0f, bc); pinHudPlotRot(px, py + 1.0f, bc);
          pinHudPlotRot(px - 1.0f, py - 1.0f, bc); pinHudPlotRot(px + 1.0f, py - 1.0f, bc);
          pinHudPlotRot(px - 1.0f, py + 1.0f, bc); pinHudPlotRot(px + 1.0f, py + 1.0f, bc);
        }
      }
    }
  }
  float sx = sx0;
  for (const char *p = s; *p; p++, sx += 4.0f) {
    const unsigned ch = (unsigned char)*p;
    if (ch < 32 || ch > 127 || ch == ' ') continue;
    const uint8_t *g = PIN_FONT[ch - 32];
    for (int row = 0; row < 8; row++) {
      const uint8_t bits = g[row];
      if (!bits) continue;
      for (int col = 0; col < 8; col++) {
        if ((bits & (1u << col)) == 0) continue;
        pinHudPlotRot(sx + (float)col, (float)(sy + row), c);
      }
    }
  }
}

// 顶部圆弧三元素：left / mid / right 沿半径 PIN_HUD_ARC_R 的圆（圆心 63.5,63.5）排布，mid 在正顶，左右对称下移；
// 输出 outHalfRad = 三项字符整体在最外缘所占的半张角（供底部 Boss 血条弧取相同弧长）
#define PIN_HUD_ARC_R 51.0f
static void pinHudTopArc(const char *left, const char *mid, const char *right, int c, int bc, float &outHalfRad) {
  const float R = PIN_HUD_ARC_R;
  const int nl = (int)strlen(left), nm = (int)strlen(mid), nr = (int)strlen(right);
  const float wl = (float)nl * 4.0f, wm = (float)nm * 4.0f, wr = (float)nr * 4.0f;
  const float hmax = (wl > wr ? wl : wr) * 0.5f;
  float dx = wm * 0.5f + hmax + 5.0f;        // 中项半宽 + 侧项最大半宽 + 间隔 5px
  if (dx > R - 8.0f) dx = R - 8.0f;
  const float yOff = sqrtf(R * R - dx * dx);
  const float yMid = 63.5f - R;
  const float ySide = 63.5f - yOff;
  pinHudPrintArc(mid, 63.5f, yMid, c, bc);
  pinHudPrintArc(left, 63.5f - dx, ySide, c, bc);
  pinHudPrintArc(right, 63.5f + dx, ySide, c, bc);
  const float outerX = dx + hmax + 1.0f;
  outHalfRad = atan2f(outerX, yOff);
}

// Boss health bar: half-length straight bar at bottom center (fixed screen orientation).
// Logical 128x128: width 62 (x=33..94), height 11 (y=104..114), white border + "boss" label,
// red fill inside x0+2..x1-2 (58 px) proportional to health.
#define PIN_BOSS_BAR_W   62
#define PIN_BOSS_BAR_H   11
#define PIN_BOSS_BAR_X0  33
#define PIN_BOSS_BAR_Y0  104
static void pinHudBossBar() {
  if (pinMaxBossHealth <= 0) return;
  const int x0 = PIN_BOSS_BAR_X0, y0 = PIN_BOSS_BAR_Y0;
  const int x1 = x0 + PIN_BOSS_BAR_W - 1;
  const int y1 = y0 + PIN_BOSS_BAR_H - 1;
  float frac = (float)pinBossHealth / (float)pinMaxBossHealth;
  if (frac < 0.0f) frac = 0.0f;
  else if (frac > 1.0f) frac = 1.0f;
  const int innerX0 = x0 + 2, innerX1 = x1 - 2;
  const int innerW = innerX1 - innerX0 + 1;          // 58 px
  int fw = (int)lroundf(frac * (float)innerW);
  if (fw < 0) fw = 0; else if (fw > innerW) fw = innerW;
  if (pinBossHealth > 0 && fw < 1) fw = 1;
  if (fw > 0) pinRectfill((float)innerX0, (float)(y0 + 2), (float)(innerX0 + fw - 1), (float)(y1 - 2), 8);
  pinRect((float)x0, (float)y0, (float)x1, (float)y1, 7);
  pinPrint("boss", (float)(x0 + 3), (float)(y0 + 3), 7);
  pinHudBossX0 = x0; pinHudBossY0 = y0; pinHudBossX1 = x1; pinHudBossY1 = y1;
  pinHudBossFill = fw; pinHudBossInnerW = innerW;
}

static void pinUiDraw() {
  pinHudBossFill = -1;
  if (pinIsTitleLevel) {
    if (pinToastUntil && (int32_t)(millis() - pinToastUntil) < 0) {
      pinPrintOutline(pinToastText, 64.0f, 98.0f, pinToastCol, 0, PIN_ALIGN_CENTER);
    } else {
      pinPrintOutline("<press up to start>", 64.0f, 98.0f, 7, (pinMod(pinTime(), 0.4f) > 0.2f) ? 8 : 0, PIN_ALIGN_CENTER);
    }
    pinPrintOutline("guerragames 2019", 64.0f, 106.0f, 7, 0, PIN_ALIGN_CENTER);
  } else if (pinGameFinished) {
    pinPrintOutline("good job! game finished!", 64.0f, 62.0f, 7, 0, PIN_ALIGN_CENTER);
    pinPrintOutline("brag about it on the webs!", 64.0f, 72.0f, 7, 0, PIN_ALIGN_CENTER);
    char ng[40];
    if (pinNewGamePlus > 0) snprintf(ng, sizeof(ng), "<press up for ng+%d>", pinNewGamePlus + 1);
    else snprintf(ng, sizeof(ng), "<press up for ng+>");
    pinPrintOutline(ng, 64.0f, 82.0f, 7, 0, PIN_ALIGN_CENTER);
  } else if (pinLevelFinished) {
    pinPrintOutline("level finished!", 64.0f, 83.0f, 7, 0, PIN_ALIGN_CENTER);
    pinPrintOutline("<press up to continue>", 64.0f, 92.0f, 7, 0, PIN_ALIGN_CENTER);
  }
  if (pinGameSaved > 0.0f && pinMod(pinGameSaved, 0.2f) > 0.1f) {
    pinPrintOutline("game saved", 64.0f, 110.0f, 7, 0, PIN_ALIGN_CENTER);
  }
  const bool exit_active = pinIsExitActive();
  int c = 7, bc = 0;
  if (!pinIsTitleLevel && exit_active && pinMod(pinTime(), 0.4f) > 0.2f) { c = 0; bc = 10; }
  char tt[16];
  pinTimeToText(pinGameTime, tt, sizeof(tt));
  char leftBuf[24] = "";
  char rightBuf[24] = "";
  if (pinIsTitleLevel) {
    // /：标题画面入口改用小写字母（与 "guerragames 2019" 相同字高字体），并排在顶部圆弧两侧
    snprintf(leftBuf, sizeof(leftBuf), "cal");
    snprintf(rightBuf, sizeof(rightBuf), "sens:%d", pinTiltSens);
  } else {
    snprintf(leftBuf, sizeof(leftBuf), "%d/%d", pinPickupsTotal - pinPickupsActiveCount, pinPickupsTotal);
    if (pinNewGamePlus >= 1) snprintf(rightBuf, sizeof(rightBuf), "lvl:%d.%d", pinNewGamePlus, pinCurrentLevel);
    else snprintf(rightBuf, sizeof(rightBuf), "lvl:%d", pinCurrentLevel);
  }
  // 上下圆弧 HUD 按重力方向旋转（保持玩家视角垂直：上部弧在最顶、下部血条在最底）
  const float rot = pinHudGravityRotRad();
  pinHudSetRot(rot);
  pinHudLastRotDeg = rot * (180.0f / PIN_PI_F);
  float arcHalf = 0.0f;
  pinHudTopArc(leftBuf, tt, rightBuf, c, bc, arcHalf);
  pinHudLastArcDeg = arcHalf * (180.0f / PIN_PI_F);
  if (!pinIsTitleLevel && pinIsBossLevel) pinHudBossBar();
}

// ---------------------------------------------------------------------------
// Backgrounds (20 procedural backgrounds, faithful port from code.lua)
// ---------------------------------------------------------------------------
static int pinBgIter = 50;
static bool pinBgLow = false;

static inline int pinCol0(const uint8_t *colors, int n, int idx0) {
  return (idx0 >= 0 && idx0 < n) ? (int)colors[idx0] : 0;
}
static inline float pinRndb() { return 64.0f - pinRnd(128.0f); }

static void pinBgSplatters(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const int c = pinPget(x, y);
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    pinLine(x, y, x + 8.0f * nx, y + 8.0f * ny, c);
    pinCircfill(x + 8.0f * nx, y + 8.0f * nx, pinRnd(3.0f), colors[(int)pinFloorF(pinRnd((float)n))]);
  }
}
static void pinBgSphere(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    const float s = pinMinF((128.0f - m) / 26.0f, 4.0f);
    pinCircfill(x, y, s, colors[(int)pinFloorF(pinRnd((float)n))]);
    pinCirc(x, y, s, 0);
  }
}
static void pinBgLinesAndBubbles(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const int c = pinPget(x, y);
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    pinLine(0.0f, 0.0f, 128.0f * nx, 128.0f * ny, c);
    pinCirc(x, y, pinRnd(8.0f), pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1)))));
  }
}
static void pinBgSpiral(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const float r = sqrtf(x * x + y * y);
    const float a = pinAtan2(x, y) + r / 128.0f + pinTime() / 40.0f;
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    pinLine(x, y, x + 8.0f * pinCos(a), y + 8.0f * pinSin(a),
            pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1)))));
  }
}
static void pinBgCircles(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = 128.0f - pinRnd(256.0f), y = 128.0f - pinRnd(256.0f);
    pinCirc(x, y, pinRnd(32.0f), 0);
    pinCirc(0.0f, 0.0f, x, pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1)))));
  }
}
static void pinBgBlocks(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const int color = pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1))));
    const float r = pinRnd(256.0f), dr = 12.0f;
    const float a = pinRnd(), da = 0.025f;
    const float r1 = r + dr, r2 = r - dr;
    const float a1 = a + da, a2 = a - da;
    const float ca1 = pinCos(a1), sa1 = pinSin(a1), ca2 = pinCos(a2), sa2 = pinSin(a2);
    pinLine(r1 * ca1, r1 * sa1, r2 * ca1, r2 * sa1, color);
    pinLine(r1 * ca2, r1 * sa2, r2 * ca2, r2 * sa2, color);
    pinLine(r1 * ca1, r1 * sa1, r1 * ca2, r1 * sa2, color);
    pinLine(r2 * ca1, r2 * sa1, r2 * ca2, r2 * sa2, color);
  }
}
static void pinBgBubbles(const uint8_t *colors, int n) {
  (void)n;
  for (int i = 0; i <= pinBgIter / 5; i++) {
    const float x = pinRndb(), y = pinRndb();
    const float r = 2.0f + pinRnd(8.0f);
    pinCircfill(x, y, r, colors[0]);
    pinCircfill(x, y, 3.0f * r / 4.0f, colors[1]);
    pinCircfill(x, y, r / 2.0f, colors[2]);
    pinCircfill(x, y, r / 4.0f, colors[3]);
  }
}
static void pinBgDrip(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const int c = pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1))));
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    pinLine(x, y, x + 8.0f * nx, y + 8.0f * ny, c);
  }
}
static void pinBgRainbowSplat(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    const float ci = pinMod(m / 8.0f + pinTime() / 5.0f, (float)n);
    pinCircfill(x, y, pinRnd(4.0f), colors[(int)pinFloorF(ci)]);
  }
}
static void pinBgFire(const uint8_t *colors, int n) {
  const float time = pinTime() / 50.0f;
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    const float a = pinAtan2(nx, ny);
    const float ci = pinMod(pinSin(m / 32.0f + time) + pinCos(a * 3.0f + time) + time * 5.0f, (float)n);
    pinCircfill(x, y, 1.0f, colors[(int)pinFloorF(ci)]);
  }
}
static void pinBgText(const uint8_t *colors, int n) {
  static const char *const strs[3] = {"pico8", "guerragames", "pinballvania"};
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = 128.0f - pinRnd(256.0f), y = 128.0f - pinRnd(256.0f);
    const int c = pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1))));
    pinRectfill(x, y, x + 4.0f, y + 6.0f, 0);
    pinPrint(strs[(int)pinFloorF(pinRnd(3.0f))], pinFloorF(x / 4.0f) * 4.0f, pinFloorF(y / 6.0f) * 6.0f, c);
  }
}
static void pinBgRainbowSpiral(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    const float a = pinAtan2(nx, ny);
    const float ci = pinMod(a * 4.0f * (float)n + m / 12.0f - pinTime() / 10.0f, (float)n);
    pinCircfill(x, y, pinRnd(3.0f), colors[(int)pinFloorF(ci)]);
  }
}
static void pinBgStar(const uint8_t *colors, int n) {
  const float time = pinTime() / 80.0f;
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    const float a = pinAtan2(nx, ny);
    const float s = pinSin(m / 16.0f - time + m / 128.0f * pinCos(a * 5.0f + time / 5.0f));
    const int ci = (int)pinFloorF(pinMaxF(0.0f, s) * (float)n);
    pinCircfill(x, y, 1.0f, pinCol0(colors, n, ci));
  }
}
static void pinBgWhitenoise(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const int c = pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1))));
    if (pinRnd() > 0.5f) pinLine(x, y, x, y + 5.0f, c);
    else pinLine(x, y, x + 5.0f, y, c);
  }
}
static void pinBgSwirl(const uint8_t *colors, int n) {
  const float time = pinTime() / 80.0f;
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    float nx, ny, m;
    pinNormalize(x, y, &nx, &ny, &m);
    const float a = pinAtan2(nx, ny) + time;
    const int c = pinPget(x, y);
    pinLine(x, y, x - m * 0.2f * pinCos(a), y - m * 0.2f * pinSin(a), c);
    if (c == 0) {
      const int c2 = pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1))));
      pinPset(x, y, c2);
    }
  }
}
static void pinBgVirus(const uint8_t *colors, int n) {
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    int v = 1;
    for (int ii = -1; ii <= 1; ii++)
      for (int jj = -1; jj <= 1; jj++)
        if (pinPget(x + (float)ii, y + (float)jj) != 0) v++;
    pinPset(x, y, pinCol0(colors, n, v - 1));
    if (pinRnd() > 0.9995f) {
      const float rx = pinRndb(), ry = pinRndb();
      pinCircfill(rx, ry, pinRnd(24.0f), 0);
    }
    if (pinRnd() > 0.999f) {
      const int c = (n > 0) ? colors[n - 1] : 0;
      const float rx = pinRndb(), ry = pinRndb();
      if (pinPget(rx, ry) == 0) pinCircfill(rx, ry, pinRnd(4.0f), c);
    }
  }
}
static void pinBgMaps(const uint8_t *colors, int n) {
  const float time = pinTime() / 40.0f;
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const float r = pinAbsF(4.0f * pinSin(time));
    const int c = pinPget(x, y);
    pinRectfill(x - r, y - r, x + r, y + r, c);
    if (pinRnd() > 0.99f) {
      const int c2 = pinCol0(colors, n, (int)pinFloorF(pinRnd((float)(n + 1))));
      pinRectfill(x - r, y - r, x + r, y + r, c2);
    }
  }
}
static void pinBgCthulhu(const uint8_t *colors, int n) {
  (void)colors; (void)n;
  const float time = pinTime() / 160.0f;
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const float a = pinAtan2(x, y) + time / 8.0f;
    const float r = sqrtf(x * x + y * y) / 256.0f * pinSin(time);
    const float aa = time + pinSin(a);
    const int col = (int)pinFloorF(pinMod(16.0f * (r + a + aa), 4.0f));
    pinCircfill(x, y, 1.0f, col);
  }
}
static void pinBgFurrySpiral(const uint8_t *colors, int n) {
  (void)colors; (void)n;
  const float time = pinTime() / 160.0f;
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    const float g = time - pinSin(time) - pinAtan2(x, y);
    const int col = (int)pinFloorF(pinMod(16.0f * (sqrtf(x * x + y * y) / 128.0f - g), 4.0f));
    pinLine(x, y, x + 6.0f * pinSin(g), y + 6.0f * pinCos(g), col);
  }
}
static void pinBgBlood(const uint8_t *colors, int n) {
  (void)colors; (void)n;
  if (pinRnd() > 0.95f) {
    const float x = pinRndb(), y = pinRndb();
    const float rr = 2.0f + pinRnd(6.0f);
    const int c = pinRnd() > 0.4f ? 8 : 0;
    pinCircfill(x, y, rr, c);
  }
  for (int i = 0; i <= pinBgIter; i++) {
    const float x = pinRndb(), y = pinRndb();
    if (pinPget(x, y) != 8) {
      pinCirc(x, y, 1.0f, 0);
    } else {
      pinLine(x, y + 1.0f, x, y + pinRnd(8.0f), 8);
    }
  }
}
static void pinBackgroundDraw() {
  memcpy(gPinFb, gPinBg, (size_t)PIN_W * PIN_H);
  // 原版 cpu<0.9 ? 50 : 20；本机估计值含推屏耗时，加 0.90/0.72 回差避免逐帧来回切换
  if (!pinBgLow) { if (pinCpuEst >= 0.90f) pinBgLow = true; }
  else { if (pinCpuEst < 0.72f) pinBgLow = false; }
  pinBgIter = pinBgLow ? 20 : 50;
  const int idx = pinMaxI(1, pinMinI(pinCurrentLevel, PIN_BG_COUNT));
  const uint8_t *colors = kPinBgColors[idx - 1];
  const int n = kPinBgColorLen[idx - 1];
  switch (idx) {
    case 1: pinBgSplatters(colors, n); break;
    case 2: pinBgSphere(colors, n); break;
    case 3: pinBgCircles(colors, n); break;
    case 4: pinBgSpiral(colors, n); break;
    case 5: pinBgLinesAndBubbles(colors, n); break;
    case 6: pinBgBlocks(colors, n); break;
    case 7: pinBgBubbles(colors, n); break;
    case 8: pinBgDrip(colors, n); break;
    case 9: pinBgRainbowSplat(colors, n); break;
    case 10: pinBgFire(colors, n); break;
    case 11: pinBgText(colors, n); break;
    case 12: pinBgRainbowSpiral(colors, n); break;
    case 13: pinBgStar(colors, n); break;
    case 14: pinBgWhitenoise(colors, n); break;
    case 15: pinBgSwirl(colors, n); break;
    case 16: pinBgVirus(colors, n); break;
    case 17: pinBgMaps(colors, n); break;
    case 18: pinBgCthulhu(colors, n); break;
    case 19: pinBgFurrySpiral(colors, n); break;
    default: pinBgBlood(colors, n); break;
  }
  memcpy(gPinBg, gPinFb, (size_t)PIN_W * PIN_H);
}

// ---------------------------------------------------------------------------
// Circle text (title logo dots) + arrow
// ---------------------------------------------------------------------------
static void pinDrawCircleText(const uint8_t text[8][54], float x, float y, bool wave) {
  const bool blink = pinMod(pinTime(), 0.4f) > 0.2f;
  for (int j = 0; j <= 7; j++) {
    for (int i = 0; i <= 53; i++) {
      if (text[j][i] == 0) continue;
      const float a = pinCamA + 0.375f + 0.8f * (float)i / 53.0f;
      float r = pinCamS * (28.0f + 3.0f * (float)j) * 0.7f;
      if (wave) r += 8.0f * pinSin(pinTime() * 0.5f + (float)i / 53.0f + (float)j / 7.0f * 0.1f);
      const float ox = r * pinCos(a), oy = r * pinSin(a);
      pinCircfill(x + ox, y + oy, 3.0f, blink ? 2 : 7);
    }
  }
  for (int j = 0; j <= 7; j++) {
    for (int i = 0; i <= 53; i++) {
      if (text[j][i] == 0) continue;
      const float a = pinCamA + 0.375f + 0.8f * (float)i / 53.0f;
      float r = pinCamS * (28.0f + 3.0f * (float)j) * 0.7f;
      if (wave) r += 8.0f * pinSin(pinTime() * 0.5f + (float)i / 53.0f + (float)j / 7.0f * 0.1f);
      const float ox = r * pinCos(a), oy = r * pinSin(a);
      pinCircfill(x + ox, y + oy, 2.0f, 7);
    }
  }
}
static void pinArrowDraw(int color) {
  const float st = 0.0f;   // 原版 `0.8*sin(t)`（t 为函数对象）在 PICO-8 中恒为 0
  const float scale = pinArrowScale;
  pinArrowX += 0.1f * (pinArrowTx - pinArrowX);
  pinArrowY += 0.1f * (pinArrowTy - pinArrowY);
  const float cosa = pinArrowNy, sina = pinArrowNx;
  float px, py;
  {
    const float x = kPinArrowPts[0][0] * (scale * (5.0f + st));
    const float y = kPinArrowPts[0][1] * (scale * (5.0f - st));
    px = x * cosa - y * sina;
    py = x * sina + y * cosa;
  }
  for (int i = 1; i < 9; i++) {
    const float x0 = kPinArrowPts[i][0] * (scale * (5.0f + st));
    const float y0 = kPinArrowPts[i][1] * (scale * (5.0f - st));
    const float x = x0 * cosa - y0 * sina;
    const float y = x0 * sina + y0 * cosa;
    const float ax = pinArrowX + x, ay = pinArrowY + y;
    const float pax = pinArrowX + px, pay = pinArrowY + py;
    pinLine(ax + 1, ay, pax + 1, pay, 0);
    pinLine(ax - 1, ay, pax - 1, pay, 0);
    pinLine(ax, ay + 1, pax, pay + 1, 0);
    pinLine(ax, ay - 1, pax, pay - 1, 0);
    pinLine(ax + 1, ay + 1, pax + 1, pay + 1, 0);
    pinLine(ax - 1, ay - 1, pax - 1, pay - 1, 0);
    pinLine(ax - 1, ay + 1, pax - 1, pay + 1, 0);
    pinLine(ax + 1, ay - 1, pax + 1, pay - 1, 0);
    px = x; py = y;
  }
  {
    const float x = kPinArrowPts[0][0] * (scale * (5.0f + st));
    const float y = kPinArrowPts[0][1] * (scale * (5.0f - st));
    px = x * cosa - y * sina;
    py = x * sina + y * cosa;
  }
  for (int i = 1; i < 9; i++) {
    const float x0 = kPinArrowPts[i][0] * (scale * (5.0f + st));
    const float y0 = kPinArrowPts[i][1] * (scale * (5.0f - st));
    const float x = x0 * cosa - y0 * sina;
    const float y = x0 * sina + y0 * cosa;
    pinLine(pinArrowX + x, pinArrowY + y, pinArrowX + px, pinArrowY + py, color);
    px = x; py = y;
  }
}

// ---------------------------------------------------------------------------
// Circles draw
// ---------------------------------------------------------------------------
static void pinCirclesDraw() {
  PinDrawCirc dc[PIN_MAX_CIRCLES];
  float px, py;
  pinTransform(pinPlayer.x, pinPlayer.y, pinCamMat, &px, &py);
  for (int i = 0; i < pinCircleCount; i++) {
    const PinCircle &c = gPinCircles[i];
    float x, y;
    pinTransform(c.x, c.y, pinCamMat, &x, &y);
    dc[i].x = x; dc[i].y = y; dc[i].r = c.r * pinCamS;
    dc[i].obs_r = (c.obstacle_r + c.obstacle_r * 0.5f * c.bumped_t * 5.0f) * pinCamS;
    dc[i].ci = i;
  }
  const int bgIdx = pinMaxI(1, pinMinI(pinCurrentLevel, PIN_BG_COUNT));
  const uint8_t *colors = kPinBgColors[bgIdx - 1];
  const int cn = kPinBgColorLen[bgIdx - 1];
  const int c = colors[cn - 1], bc = 5;
  for (int k = 0; k < pinCircleCount; k++) {
    pinCirc(dc[k].x, dc[k].y, dc[k].r + 4.0f, bc);
    pinCirc(dc[k].x, dc[k].y, dc[k].r + 3.0f, bc);
  }
  for (int k = 0; k < pinCircleCount; k++) {
    pinCirc(dc[k].x, dc[k].y, dc[k].r + 2.0f, c);
    pinCirc(dc[k].x, dc[k].y, dc[k].r + 1.0f, c);
    pinCirc(dc[k].x, dc[k].y, dc[k].r, c);
  }
  pinSetFillp(0x5A5A);
  for (int k = 0; k < pinCircleCount; k++) pinCircfill(dc[k].x, dc[k].y, dc[k].r - 1.0f, 0x10);
  pinSetFillp(0);
  const bool exit_active = pinIsExitActive();
  for (int k = 0; k < pinCircleCount; k++) {
    float s = dc[k].r * 0.5f;
    const PinCircle &circ = gPinCircles[dc[k].ci];
    if (circ.boss_damaged_done) {
      pinCirc(dc[k].x, dc[k].y, s * 0.25f + 2.0f, 8);
      pinCirc(dc[k].x, dc[k].y, s * 0.25f, 8);
    }
    if (dc[k].ci == pinStartCircle) {
      pinCirc(dc[k].x, dc[k].y, s, 7);
      pinCirc(dc[k].x, dc[k].y, s - 2.0f, 7);
    } else if (dc[k].ci == pinGoalCircle) {
      if (exit_active) {
        s = dc[k].r * 0.5f + 2.0f * pinSin(pinTime());
        pinCircfill(dc[k].x, dc[k].y, s, 0);
      }
      pinCirc(dc[k].x, dc[k].y, s, 10);
      pinCirc(dc[k].x, dc[k].y, s - 2.0f, 10);
      if (exit_active) pinPrintOutline("exit", dc[k].x + 1.0f, dc[k].y - 2.0f, 7, 5, PIN_ALIGN_CENTER);
    }
  }
  const bool draw_bumpers = (!pinIsBossLevel) || (pinBossHealth > 0);
  if (draw_bumpers) {
    for (int k = 0; k < pinCircleCount; k++) {
      const PinCircle &circle = gPinCircles[dc[k].ci];
      for (int i = 1; i <= circle.obstacle_count; i++) {
        const float x = dc[k].x + circle.dx[i - 1], y = dc[k].y + circle.dy[i - 1];
        const int bcol = circle.is_bumper ? (pinIsBossLevel ? 11 : 8) : (circle.is_moving ? 13 : 5);
        const float s = dc[k].obs_r;
        pinCircfill(x, y, s + 1.0f, bcol);
        if (circle.is_bumper) pinCirc(x, y, s + 3.0f, bcol);
      }
      for (int i = 1; i <= circle.obstacle_count; i++) {
        const float x = dc[k].x + circle.dx[i - 1], y = dc[k].y + circle.dy[i - 1];
        int cc = 13;
        if (pinIsBossLevel) cc = 3;
        else if (circle.is_bumper) cc = 7;
        else if (circle.is_moving || circle.is_expanding) cc = 12;
        const float s = dc[k].obs_r;
        pinCircfill(x, y, s, cc);
      }
      if (pinIsBossLevel && pinBossHealth > 0 && circle.obstacle_count > 0) {
        const float x = dc[k].x + circle.dx[0], y = dc[k].y + circle.dy[0];
        const int bcol = 11;
        const float s = dc[k].obs_r;
        if (circle.boss_damaged_t > 0.0f) {
          pinLine(x - s / 3.0f, y, x + s / 3.0f, y, bcol);
        } else {
          pinCircfill(x, y, s / 2.0f, 7);
          float nx, ny, m;
          pinNormalize(x - px, y - py, &nx, &ny, &m);
          pinCircfill(x - s / 5.0f * nx, y - s / 5.0f * ny, s / 5.0f, 0);
        }
      }
      if (pinIsTitleLevel || pinGameFinished) {
        pinDrawCircleText(pinTitleText, dc[k].x, dc[k].y, pinGameFinished);
      }
    }
  }
  const PinCircle &cur = gPinCircles[pinCurrentCircle];
  float x, y;
  pinTransform(cur.x, cur.y, pinCamMat, &x, &y);
  if (pinIsTitleLevel || pinGameFinished) {
    pinDrawCircleText(pinTitleText, x, y, pinGameFinished);
  } else if (pinArrowDisabledT <= 0.25f) {
    if (pinObjectiveCircle >= 0 && pinObjectiveCircle != pinCurrentCircle) {
      const PinCircle &obj = gPinCircles[pinObjectiveCircle];
      float ox, oy;
      pinTransform(obj.x, obj.y, pinCamMat, &ox, &oy);
      const float dx = ox - x, dy = oy - y;
      float nx, ny, m;
      pinNormalize(dx, dy, &nx, &ny, &m);
      const float r = (cur.r + 4.0f) * pinCamS + 4.0f * pinSin(pinTime());
      pinArrowTx = x + r * nx;
      pinArrowTy = y + r * ny;
      pinArrowNx = nx;
      pinArrowNy = -ny;
      pinArrowScale = 0.8f * (1.0f - pinMid(0.0f, pinArrowDisabledT * 4.0f, 1.0f));
      int color = (pinMod(pinTime(), 0.4f) > 0.2f) ? 11 : 3;
      if (pinIsBossLevel && pinBossHealth > 0) color = (pinMod(pinTime(), 0.4f) > 0.2f) ? 11 : 8;
      else if (pinObjectiveCircle == pinGoalCircle) color = (pinMod(pinTime(), 0.4f) > 0.2f) ? 7 : 10;
      pinArrowDraw(color);
    }
  }
}

// ---------------------------------------------------------------------------
// Frame draw / update step
// ---------------------------------------------------------------------------
static void pinDrawFrame() {
  pinCamIx = (int)pinFloorF(pinShakeX - 64.0f);
  pinCamIy = (int)pinFloorF(pinShakeY - 64.0f);
  pinBackgroundDraw();
  pinCirclesDraw();
  pinPickupsDraw();
  pinPartsDraw();
  pinPlayerDraw();
  pinCamIx = 0;
  pinCamIy = 0;
  pinUiDraw();
}
static void pinUpdateStep() {
  pinTimeSec += PIN_FRAME;
  if (!pinIsTitleLevel && !pinLevelFinished) pinGameTime += PIN_FRAME;
  pinUpdateScreenEffects();
  pinCamUpdate();
  pinCirclesUpdate();
  pinPickupsUpdate();
  pinPlayerUpdate();
  pinPartsUpdate();
  pinUiUpdate();
  pinBtnp2 = false;
}

// ---------------------------------------------------------------------------
// Input / IMU (QMI8658 tilt & rotation) / touch long-press / power exit
// ---------------------------------------------------------------------------
static bool gPinActive = false;
static bool gPinNeedInit = false;
static bool gPinTDown = false, gPinSimDown = false, gPinTitleUiHeld = false;
static uint8_t gPinTMiss = 0;
static unsigned long gPinTLastSeen = 0, gPinTouchDownAt = 0;
static bool pinFastDropHeld = false;
static uint32_t gPinNextFrameUs = 0;
static uint32_t gPinFrameCount = 0, gPinLastRenderUs = 0, gPinLastPushUs = 0;
static bool sPinPwrPrev = false, sPinPwrTapPending = false;
static unsigned long sPinPwrDownAt = 0, sPinPwrTapAt = 0;

// IMU state (): tilt = XY-plane gravity direction (atan2(ay,ax)) delta from zero direction,
// right/CW-positive; gyro Z rate right/CW-positive dps.
#define PIN_TILT_ENTER_DEG 12.0f
#define PIN_TILT_EXIT_DEG 7.0f
#define PIN_ROT_ENTER_DPS 45.0f
#define PIN_ROT_EXIT_DPS 25.0f
static bool pinImuOk = false;
static float pinImuAx = 0.0f, pinImuAy = 0.0f, pinImuAz = 0.0f, pinImuGz = 0.0f;
static float pinTiltRawDeg = 0.0f;      // 原始倾斜偏差（未乘灵敏度，右正）
static float pinTiltCurDeg = 0.0f;      // 右正，已乘灵敏度增益并低通
static float pinYawBias = 0.0f;         // gyro Z zero bias (dps)
static float pinYawRate = 0.0f;         // right/CW-positive rate (low-passed dps)
static bool pinTiltLeftState = false, pinTiltRightState = false;
static bool pinRotLeftState = false, pinRotRightState = false;
static bool pinDbgTiltEn = false, pinDbgRotEn = false, pinDbgDrop = false;
static bool pinDbgGravEn = false;       // 调试：覆盖加速度计读数（#PINGAMEGRAV）
static float pinDbgGravX = 0.0f, pinDbgGravY = 0.0f, pinDbgGravZ = 0.0f;
static float pinDbgTiltDeg = 0.0f, pinDbgRotDps = 0.0f;
static uint32_t pinImuLastMs = 0;
static uint32_t pinTiltAutoMs = 0;
static float pinTiltAutoAng = 0.0f;
static bool pinTiltAutoHas = false;
// Auto-zero once after entering the game (prevents playing without a calibration reference).
static bool pinEntryAutoCalPending = false;
static uint32_t pinEntryAutoCalAt = 0;
static uint8_t pinEntryCalState = 0;   // 0 pending, 1 auto-cal done, 2 manual CAL override

static inline float pinWrapPi(float a) {
  while (a > PIN_PI_F) a -= 2.0f * PIN_PI_F;
  while (a < -PIN_PI_F) a += 2.0f * PIN_PI_F;
  return a;
}
static inline float pinTiltSensGain() {
  return pinTiltSens <= 1 ? 0.65f : (pinTiltSens >= 3 ? 1.5f : 1.0f);
}
static void pinToastShow(const char *t, int col, uint32_t durMs) {
  snprintf(pinToastText, sizeof(pinToastText), "%s", t);
  pinToastCol = col;
  pinToastUntil = millis() + durMs;
}
static void pinTiltCfgLoad() {
  Preferences pr;
  pr.begin("roundgames", true);
  pinTiltSens = pr.getInt("pin_sens", 2);
  pinTiltCalOk = pr.getInt("pin_tz_ok", 0) != 0;
  pinTiltZeroAng = pr.getFloat("pin_tz", 0.0f);
  pr.end();
  if (pinTiltSens < 1) pinTiltSens = 1;
  else if (pinTiltSens > 3) pinTiltSens = 3;
  if (!isfinite(pinTiltZeroAng)) { pinTiltZeroAng = 0.0f; pinTiltCalOk = false; }
}
static void pinTiltCfgSave() {
  Preferences pr;
  pr.begin("roundgames", false);
  pr.putInt("pin_sens", pinTiltSens);
  pr.putInt("pin_tz_ok", pinTiltCalOk ? 1 : 0);
  pr.putFloat("pin_tz", pinTiltZeroAng);
  pr.end();
}

static void pinEvalImuStates() {
  const float tdeg = pinDbgTiltEn ? pinDbgTiltDeg : pinTiltCurDeg;
  const float rot = pinDbgRotEn ? pinDbgRotDps : pinYawRate;
  if (tdeg > PIN_TILT_ENTER_DEG) { pinTiltRightState = true; pinTiltLeftState = false; }
  else if (tdeg < -PIN_TILT_ENTER_DEG) { pinTiltLeftState = true; pinTiltRightState = false; }
  else {
    if (pinTiltRightState && tdeg < PIN_TILT_EXIT_DEG) pinTiltRightState = false;
    if (pinTiltLeftState && tdeg > -PIN_TILT_EXIT_DEG) pinTiltLeftState = false;
  }
  if (rot > PIN_ROT_ENTER_DPS) { pinRotRightState = true; pinRotLeftState = false; }
  else if (rot < -PIN_ROT_ENTER_DPS) { pinRotLeftState = true; pinRotRightState = false; }
  else {
    if (pinRotRightState && rot < PIN_ROT_EXIT_DPS) pinRotRightState = false;
    if (pinRotLeftState && rot > -PIN_ROT_EXIT_DPS) pinRotLeftState = false;
  }
}
static void pinRecalcImuStates() { pinEvalImuStates(); }

// 读取 n 次加速度/陀螺仪均值（#PINGAMEGRAV 调试覆盖优先）；返回样本数
static int pinImuReadAvg(float *oax, float *oay, float *oaz, float *ogz, int n) {
  if (!pinDbgGravEn) {
    if (!hdImuOK) return 0;
    if (!hdAwake) hdResume();
    if (!hdAwake) return 0;
  }
  float sx = 0.0f, sy = 0.0f, sz = 0.0f, gz = 0.0f;
  int cnt = 0;
  for (int i = 0; i < n; i++) {
    if (pinDbgGravEn) {
      sx += pinDbgGravX; sy += pinDbgGravY; sz += pinDbgGravZ;
      cnt++;
      continue;
    }
    AccelerometerData a;
    GyroscopeData g;
    if (hdImu.readAccel(a) && hdImu.readGyro(g)) {
      sx += a.mps2.x; sy += a.mps2.y; sz += a.mps2.z; gz += g.dps.z;
      cnt++;
    }
    delay(2);
  }
  if (cnt == 0) return 0;
  *oax = sx / (float)cnt; *oay = sy / (float)cnt; *oaz = sz / (float)cnt; *ogz = gz / (float)cnt;
  return cnt;
}

// 标零：以当前姿态的 XY 平面重力方向为零点（并重新采样陀螺 Z 零偏）。
// 需圆屏大致竖直（XY 重力>=0.55g），平放时无法判断左右方向 → 返回 -1 拒绝。
static int pinTiltCalibrate(bool save) {
  float ax, ay, az, gz;
  if (pinImuReadAvg(&ax, &ay, &az, &gz, 24) == 0) return 0;
  const float gMag = sqrtf(ax * ax + ay * ay + az * az);
  const float uMag = sqrtf(ax * ax + ay * ay);
  if (gMag < 4.0f) return 0;
  if (uMag < 0.55f * gMag) return -1;
  pinTiltZeroAng = atan2f(ay, ax);
  pinYawBias = gz;
  pinTiltCalOk = true;
  pinTiltCurDeg = 0.0f; pinTiltRawDeg = 0.0f; pinYawRate = 0.0f;
  pinTiltLeftState = pinTiltRightState = pinRotLeftState = pinRotRightState = false;
  pinImuAx = ax; pinImuAy = ay; pinImuAz = az; pinImuGz = gz;
  pinTiltAutoMs = 0; pinTiltAutoHas = false;
  pinEntryAutoCalPending = false;   // successful zero (auto or manual) cancels pending entry auto-cal
  if (save) pinTiltCfgSave();
  return 1;
}

static void pinImuInit() {
  pinImuOk = false;
  pinDbgTiltEn = false; pinDbgRotEn = false; pinDbgDrop = false; pinDbgGravEn = false;
  pinDbgTiltDeg = 0.0f; pinDbgRotDps = 0.0f;
  pinDbgGravX = 0.0f; pinDbgGravY = 0.0f; pinDbgGravZ = 0.0f;
  pinTiltCurDeg = 0.0f; pinTiltRawDeg = 0.0f; pinYawRate = 0.0f;
  pinYawBias = 0.0f;
  pinTiltLeftState = pinTiltRightState = pinRotLeftState = pinRotRightState = false;
  pinImuLastMs = 0;
  pinTiltAutoMs = 0; pinTiltAutoHas = false;
  pinToastUntil = 0; pinToastText[0] = 0;
  pinTiltCfgLoad();
  // Resume the IMU if it was left suspended by a previous game's exit; otherwise reads fail
  // and entry auto-zero never runs (manual CAL worked only because pinImuReadAvg resumes it).
  if (!hdAwake) hdResume();
  // Schedule one entry auto-zero after 350 ms (lets IMU/screen settle; session only, not saved to NVS).
  pinEntryAutoCalPending = true;
  pinEntryAutoCalAt = millis() + 350UL;
  pinEntryCalState = 0;
  if (!hdImuOK) {
    Serial.println("[pin] imu not available (tilt/rotate disabled)");
    return;
  }
  pinImuOk = true;
  Serial.printf("[pin] imu ok cal=%d zeroAng=%.1f sens=%d gain=%.2f\n",
                (int)pinTiltCalOk, pinTiltZeroAng * (180.0f / PIN_PI_F), pinTiltSens, pinTiltSensGain());
}

static void pinImuTick(unsigned long nowMs) {
  if (!pinImuOk) {
    static uint32_t lastTry = 0;
    if (nowMs - lastTry >= 1000UL && hdImuOK) {
      lastTry = (uint32_t)nowMs;
      pinImuOk = true;
      Serial.println("[pin] imu resume");
    }
    if (!pinImuOk && !pinDbgGravEn) return;
  }
  if (nowMs - pinImuLastMs < 30UL) return;
  const uint32_t dtMs = pinImuLastMs ? (uint32_t)(nowMs - pinImuLastMs) : 30U;
  pinImuLastMs = (uint32_t)nowMs;
  float ax, ay, az, gz;
  if (pinDbgGravEn) {
    ax = pinDbgGravX; ay = pinDbgGravY; az = pinDbgGravZ; gz = 0.0f;
  } else {
    if (!hdAwake) hdResume();
    if (!hdAwake) return;
    AccelerometerData a;
    GyroscopeData g;
    if (!hdImu.readAccel(a) || !hdImu.readGyro(g)) return;
    ax = a.mps2.x; ay = a.mps2.y; az = a.mps2.z; gz = g.dps.z;
  }
  const float gMag = sqrtf(ax * ax + ay * ay + az * az);
  if (gMag < 1.0f) return;
  const float uMag = sqrtf(ax * ax + ay * ay);
  pinImuAx = ax; pinImuAy = ay; pinImuAz = az; pinImuGz = gz;
  const float ang = atan2f(ay, ax);
  // Entry auto-zero: use the current grip posture; wait until the screen is held upright,
  // and let a successful manual CAL cancel/override it.
  if (pinEntryAutoCalPending && (int32_t)(nowMs - pinEntryAutoCalAt) >= 0) {
    if (gMag > 4.0f && uMag >= 0.55f * gMag) {
      const int r = pinTiltCalibrate(false);
      if (r == 1) {
        pinEntryAutoCalPending = false;
        pinEntryCalState = 1;
        Serial.printf("[pin] entry auto-cal ok zeroAng=%.1f rawA=(%.2f,%.2f,%.2f) bias=%.2f\n",
                      pinTiltZeroAng * (180.0f / PIN_PI_F), pinImuAx, pinImuAy, pinImuAz, pinYawBias);
      } else {
        pinEntryAutoCalAt = nowMs + 250UL;
      }
    } else {
      pinEntryAutoCalAt = nowMs + 150UL;
    }
  }
  const float rawRight = -(gz - pinYawBias);
  const float alphaR = 1.0f - expf(-(float)dtMs / 45.0f);
  pinYawRate += (rawRight - pinYawRate) * alphaR;

  // 未标零：圆屏明显竖直（XY 重力>=0.88g，约 28° 内）且稳定 0.32s 时自动标零并保存。
  if (!pinTiltCalOk) {
    if (gMag > 4.0f && uMag >= 0.88f * gMag && fabsf(rawRight) < 60.0f) {
      if (!pinTiltAutoHas) { pinTiltAutoHas = true; pinTiltAutoAng = ang; pinTiltAutoMs = 0; }
      else if (fabsf(pinWrapPi(ang - pinTiltAutoAng)) < 0.035f) {
        pinTiltAutoMs += dtMs;
        if (pinTiltAutoMs >= 320UL) {
          pinTiltZeroAng = ang; pinYawBias = gz; pinTiltCalOk = true;
          pinTiltAutoHas = false; pinTiltCurDeg = 0.0f; pinTiltRawDeg = 0.0f; pinYawRate = 0.0f;
          pinTiltLeftState = pinTiltRightState = pinRotLeftState = pinRotRightState = false;
          pinTiltCfgSave();
          Serial.printf("[pin] tilt auto-zero ang=%.1f\n", ang * (180.0f / PIN_PI_F));
        }
      } else { pinTiltAutoAng = ang; pinTiltAutoMs = 0; }
    } else { pinTiltAutoHas = false; pinTiltAutoMs = 0; }
  }

  // 倾斜角 = XY 平面内重力方向角相对标零方向的夹角（右倾/顺时针为正）；与俯仰无关。
  // 屏幕接近平放（XY 重力<0.35g）方向不可信，按 0 处理。
  float deltaDeg = 0.0f;
  if (pinTiltCalOk && uMag >= 0.35f * gMag) {
    deltaDeg = pinWrapPi(ang - pinTiltZeroAng) * (180.0f / PIN_PI_F);
  }
  pinTiltRawDeg = deltaDeg;
  const float effDeg = deltaDeg * pinTiltSensGain();
  const float alphaT = 1.0f - expf(-(float)dtMs / 60.0f);
  pinTiltCurDeg += (effDeg - pinTiltCurDeg) * alphaT;
  pinEvalImuStates();
}

// 退回固定屏幕方位静止方案（顶部弧固定在屏幕最顶、Boss 弧固定在屏幕最底；保留弧布局/同弧长/小写字形）。
static float pinHudGravityRotRad() {
  (void)pinTiltRawDeg;
  return 0.0f;
}
static void pinReadInputs() {
  for (int i = 0; i < 6; i++) pinBtn[i] = false;
  if (gPinTDown && !gPinTitleUiHeld && !pinFastDropHeld && (millis() - gPinTouchDownAt >= PIN_LONGPRESS_MS)) {
    pinFastDropHeld = true;
    Serial.printf("[pin] long-press %lums -> fast-drop\n", (unsigned long)(millis() - gPinTouchDownAt));
  }
  pinBtn[3] = pinFastDropHeld || pinDbgDrop;
  const int ls = (pinTiltLeftState ? 1 : 0) + (pinRotLeftState ? 1 : 0);
  const int rs = (pinTiltRightState ? 1 : 0) + (pinRotRightState ? 1 : 0);
  if (ls > rs) pinBtn[0] = true;
  else if (rs > ls) pinBtn[1] = true;
}

// //：标题画面（游戏开始画面）布局/操作：
// 顶部弧左 cal —— 圆屏竖直持握时点按：重新标零重力平衡位置并持久化（与 guerragames 2019 同字高）
// 顶部弧右 sens:n —— 点按循环灵敏度 1/2/3（低/中/高倾斜增益 0.65/1.0/1.5）并持久化
static void pinTitleCalAction() {
  const int r = pinTiltCalibrate(true);
  if (r == 1) {
    pinEntryAutoCalPending = false;
    pinEntryCalState = 2;   // manual CAL overrides entry auto-cal
    pinToastShow("cal ok", 11, 1400);
    Serial.printf("[pin] tilt cal ok zeroAng=%.1f rawA=(%.2f,%.2f,%.2f) bias=%.2f\n",
                  pinTiltZeroAng * (180.0f / PIN_PI_F), pinImuAx, pinImuAy, pinImuAz, pinYawBias);
  } else if (r == -1) {
    pinToastShow("hold upright", 8, 1600);
    Serial.println("[pin] tilt cal reject: screen too flat (hold upright)");
  } else {
    pinToastShow("cal fail", 8, 1400);
    Serial.println("[pin] tilt cal fail: no imu sample");
  }
  pinTiltCurDeg = 0.0f; pinTiltRawDeg = 0.0f;
  pinEvalImuStates();
}
static void pinTitleSensCycle() {
  pinTiltSens = pinTiltSens >= 3 ? 1 : pinTiltSens + 1;
  pinTiltCfgSave();
  char buf[20];
  snprintf(buf, sizeof(buf), "tilt sens %d", pinTiltSens);
  pinToastShow(buf, 12, 1400);
  Serial.printf("[pin] tilt sens=%d gain=%.2f\n", pinTiltSens, pinTiltSensGain());
}
// 触摸坐标 lx/ly 为 466 逻辑画布；换算到 128 游戏逻辑（可见 120 逻辑=360 物理=466 画布）
static bool pinTitleUiTap(int lx, int ly) {
  if (!pinIsTitleLevel) return false;
  const int gx = 4 + (lx * 120) / 466;
  const int gy = 4 + (ly * 120) / 466;
  // HUD 为固定屏幕方位静止方案，直接按屏幕坐标命中 CAL/SENS 区域
  if (gy >= 13 && gy <= 28) {
    if (gx >= 24 && gx <= 46) { pinTitleCalAction(); return true; }
    if (gx >= 78 && gx <= 112) { pinTitleSensCycle(); return true; }
  }
  return false;
}

static void pinOnTouchDown(int lx, int ly) {
  gPinTDown = true;
  pinFastDropHeld = false;
  gPinTouchDownAt = millis();
  gPinTitleUiHeld = pinTitleUiTap(lx, ly);
  if (!gPinTitleUiHeld) pinBtnp2 = true;
  Serial.printf("[pin] touch down (%d,%d)%s\n", lx, ly, gPinTitleUiHeld ? " [title-ui]" : "");
}
static void pinOnTouchUp() {
  if (!gPinTDown) return;
  gPinTDown = false;
  pinFastDropHeld = false;
  gPinTitleUiHeld = false;
  Serial.println("[pin] touch up");
}
static void pinTouchPollHardware(unsigned long now) {
  static unsigned long lastPoll = 0;
  if (now - lastPoll < 8UL) return;
  lastPoll = now;
  if (gPinSimDown) return;
  if (!touchOK) return;
  if (touchSwallowUntilRelease) {
    int16_t sx[2] = {0}, sy[2] = {0};
    touchIrq = false;
    if (touch.getPoint(sx, sy, 1) == 0) touchSwallowUntilRelease = false;
    return;
  }
  if (!gPinTDown) touchHealthTick(now);
  int16_t x[2] = {0}, y[2] = {0};
  touchIrq = false;
  const uint8_t n = touch.getPoint(x, y, 1);
  if (n > 0) {
    panelPointToLogical(x[0], y[0]);
    lastUserAt = now;
    gPinTLastSeen = now;
    gPinTMiss = 0;
    if (!gPinTDown) pinOnTouchDown(x[0], y[0]);
  } else if (gPinTDown) {
    if (++gPinTMiss >= 3 && now - gPinTLastSeen >= 25UL) {
      gPinTMiss = 0;
      pinOnTouchUp();
    }
  }
}
void pinballGameDebugTouch(int x, int y, int down) {
  if (!gPinActive) return;
  if (down) {
    gPinSimDown = true;
    if (!gPinTDown) {
      lastUserAt = millis();
      gPinTLastSeen = lastUserAt;
      gPinTMiss = 0;
      pinOnTouchDown(x, y);
    }
  } else {
    gPinSimDown = false;
    if (gPinTDown) {
      pinOnTouchUp();
      Serial.println("[pin] dbg touch up");
    }
  }
}
void pinballGameDebugTap() {
  if (!gPinActive) return;
  pinBtnp2 = true;
  Serial.println("[pin] dbg tap");
}

static bool pinPowerTapEvent(unsigned long now) {
  if (sPinPwrTapPending && (uint32_t)(now - sPinPwrTapAt) <= 450UL) {
    sPinPwrTapPending = false;
    return true;
  }
  sPinPwrTapPending = true;
  sPinPwrTapAt = now;
  return false;
}
static void pinPowerExitPoll() {
#ifdef BOARD_ROUND_DISPLAY
  const unsigned long now = millis();
  const bool down = digitalRead(BOARD_POWER_KEY_PIN) == LOW;
  if (down && !sPinPwrPrev) sPinPwrDownAt = now;
  if (!down && sPinPwrPrev) {
    const unsigned long dur = now - sPinPwrDownAt;
    if (dur >= KEY_TAP_MIN_MS && dur <= 600UL) {
      if (pinPowerTapEvent(now)) {
        Serial.println("[pin] power double-click -> exit");
        sPinPwrPrev = false;
        pinballGameExit();
        return;
      }
    } else {
      sPinPwrTapPending = false;
    }
  }
  if (sPinPwrTapPending && (uint32_t)(now - sPinPwrTapAt) > 450UL) sPinPwrTapPending = false;
  sPinPwrPrev = down;
#endif
}
void pinballGameDebugPowerTap() {
  if (!gPinActive) return;
  if (pinPowerTapEvent(millis())) {
    Serial.println("[pin] dbg power double-click -> exit");
    pinballGameExit();
  } else {
    Serial.println("[pin] dbg power tap 1/2");
  }
}

// ---------------------------------------------------------------------------
// Present / snapshot
// ---------------------------------------------------------------------------
static uint16_t pinStreamPal[16];
static void pinStreamFillRow(uint16_t *dstSwapped, int py, int w, void *ctx) {
  (void)ctx;
  int ly = PIN_LOG_CROP + py / PIN_SCALE;
  if (ly >= PIN_H) ly = PIN_H - 1;
  const uint8_t *src = gPinFb + (size_t)ly * PIN_W + PIN_LOG_CROP;
  const int span = w / PIN_SCALE;
  for (int i = 0; i < span && i < PIN_LOG_SPAN; i++) {
    const uint16_t v = pinStreamPal[src[i]];
    const uint16_t s = (uint16_t)((v >> 8) | (v << 8));   // LCD wants high byte first
    dstSwapped[0] = s; dstSwapped[1] = s; dstSwapped[2] = s;
    dstSwapped += 3;
  }
}
static void pinPresent() {
  if (!gPinFb) return;
  memcpy(pinStreamPal, PIN_PAL_RGB565, sizeof(pinStreamPal));
  const uint32_t t1 = micros();
  fastPushStreamRows(0, 0, PIN_VIEW, PIN_VIEW, pinStreamFillRow, nullptr);
  gPinLastPushUs = micros() - t1;
  gPinFrameCount++;
}
static void pinBuildViewFromFb(const uint16_t *pal) {
  static uint16_t row3[PIN_VIEW * PIN_SCALE];
  for (int ly = PIN_LOG_CROP; ly < PIN_LOG_CROP + PIN_LOG_SPAN; ly++) {
    const uint8_t *src = gPinFb + (size_t)ly * PIN_W + PIN_LOG_CROP;
    uint16_t *r = row3;
    for (int i = 0; i < PIN_LOG_SPAN; i++) {
      const uint16_t c = pal[src[i]];
      r[0] = c; r[1] = c; r[2] = c;
      r += 3;
    }
    memcpy(row3 + PIN_VIEW, row3, PIN_VIEW * sizeof(uint16_t));
    memcpy(row3 + PIN_VIEW * 2, row3, PIN_VIEW * sizeof(uint16_t));
    const int y0 = (ly - PIN_LOG_CROP) * PIN_SCALE;
    memcpy(gPinViewMem + (size_t)y0 * PIN_VIEW, row3, sizeof(row3));
  }
}
void pinballGamePrepareSnapshot() {
  if (!gPinActive || !gPinFb) return;
  if (!gPinViewMem) gPinViewMem = (uint16_t *)ps_malloc((size_t)PIN_VIEW * PIN_VIEW * sizeof(uint16_t));
  if (!gPinViewMem) {
    Serial.println("[pin] snapshot view alloc failed (ignore)");
    return;
  }
  uint16_t pal[16];
  memcpy(pal, PIN_PAL_RGB565, sizeof(pal));
  pinBuildViewFromFb(pal);
}
const uint16_t *pinballGameViewPtr() { return gPinViewMem; }

// ---------------------------------------------------------------------------
// Boot / lifecycle
// ---------------------------------------------------------------------------
static void pinBoot() {
  pinCamA = 0.0f; pinCamAA = 0.0005f; pinCamVA = 0.0f; pinCamS = 0.0f; pinCamTransS = 1.0f;
  pinCamX = 0.0f; pinCamY = 0.0f;
  pinMatScale(1.0f, pinCamMat);
  pinShakeX = pinShakeY = 0.0f; pinShakeMaxRadius = 0.0f; pinShakeTime = 0.0f;
  pinGameSaved = 0.0f; pinTimeSec = 0.0f;
  pinDebugNoSave = false;   // normal game entry resumes NVS saving
  pinGameTime = 0.0f; pinCurrentLevel = 1; pinNewGamePlus = 0;
  pinIsTitleLevel = true; pinIsBossLevel = false;
  pinBossLevel = 0; pinBossHealth = 0; pinMaxBossHealth = 0;
  pinNextLevel = 1; pinMaxLevel = PIN_LEVEL_MAX;
  pinGameFinished = false; pinLevelFinished = false; pinLevelNextLevel = false;
  pinLevelFinishedT = 0.0f; pinLevelT = 0.0f; pinLevelRadius = 1024.0f;
  pinStartCircle = 0; pinGoalCircle = 0; pinCurrentCircle = 0; pinObjectiveCircle = -1;
  pinArrowX = 80.0f; pinArrowY = 80.0f; pinArrowTx = 80.0f; pinArrowTy = 80.0f;
  pinArrowNx = 1.0f; pinArrowNy = 0.0f; pinArrowScale = 1.0f; pinArrowDisabledT = 5.0f;
  pinPartsNext = 1; pinPartsBlink = 0.0f;
  pinPickupsNext = 1; pinPickupsActiveCount = 0; pinPickupsTotal = 0;
  pinFillp = 0; pinFillpActive = false;
  pinCamIx = 0; pinCamIy = 0;
  for (int i = 0; i < 6; i++) pinBtn[i] = false;
  pinBtnp2 = false;
  pinPlayerReset();
  // top-level: title_text = scan_text("pinballvania!")
  memset(gPinFb, 0, (size_t)PIN_W * PIN_H);
  pinRectfill(0.0f, 0.0f, 53.0f, 7.0f, 0);
  pinPrint("pinballvania!", 0.0f, 0.0f, 1);
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 54; x++)
      pinTitleText[y][x] = gPinFb[(size_t)y * PIN_W + x];
  // _init(): music(0,0,3); game_load(); memcpy(0x0,0x6000,0x2000); circles_new_title_level()
  pinAudioMusic(0, 0);
  pinGameLoad();
  memcpy(gPinBg, gPinFb, (size_t)PIN_W * PIN_H);
  pinCirclesNewTitleLevel();
  pinCpuEst = 0.5f;
  pinBgLow = false;
  pinBgIter = 50;
}

bool pinballGameActive() { return gPinActive; }

void pinballGameStart() {
  if (gPinActive) return;
  if (page != 0 || !onWaitScreen || inNav || cruiseOn || sliding || fxOn || callOn || pairOn) {
    Serial.printf("[pin] start ignored (not on standby) page=%d wait=%d nav=%d cruise=%d slide=%d fx=%d call=%d pair=%d\n",
                  page, (int)onWaitScreen, (int)inNav, (int)cruiseOn, (int)sliding, (int)fxOn, (int)callOn, (int)pairOn);
    return;
  }
  if (uiLocked) { Serial.println("[pin] start ignored (locked)"); return; }
  gPinActive = true;
  gPinNeedInit = true;
  gPinTDown = false; gPinSimDown = false; gPinTMiss = 0; gPinTLastSeen = 0; pinFastDropHeld = false; gPinTitleUiHeld = false;
  sPinPwrPrev = false; sPinPwrTapPending = false; sPinPwrDownAt = 0; sPinPwrTapAt = 0;
  lastUserAt = millis();
  bgmRequestStop();
  Serial.printf("[pin] start requested (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

static void pinInitOnce() {
  if (gPinFb) { free(gPinFb); gPinFb = nullptr; gPinBg = nullptr; }
  if (gPinStateMem) {
    free(gPinStateMem); gPinStateMem = nullptr;
    gPinPickups = nullptr; gPinParts = nullptr; gPinCircles = nullptr;
  }
  uint8_t *scr = (uint8_t *)ps_malloc((size_t)PIN_W * PIN_H * 2);
  if (!scr) scr = (uint8_t *)heap_caps_malloc((size_t)PIN_W * PIN_H * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  const size_t stateBytes = sizeof(PinPickup) * (PIN_PICKUP_COUNT + 1) +
                            sizeof(PinPart) * (PIN_PART_COUNT + 1) +
                            sizeof(PinCircle) * PIN_MAX_CIRCLES;
  void *st = ps_malloc(stateBytes);
  if (!st) st = heap_caps_malloc(stateBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!scr || !st) {
    if (scr) free(scr);
    if (st) free(st);
    Serial.printf("[pin] alloc failed scr=%p st=%p heap_int=%u psram=%u stateBytes=%u\n", scr, st,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)stateBytes);
    gPinActive = false;
    gPinNeedInit = false;
    drawWaiting(bleConnected ? WAIT_READY : WAIT_NOLINK);
    return;
  }
  gPinFb = scr;
  gPinBg = scr + (size_t)PIN_W * PIN_H;
  gPinStateMem = st;
  uint8_t *p = (uint8_t *)st;
  gPinPickups = (PinPickup *)p; p += sizeof(PinPickup) * (PIN_PICKUP_COUNT + 1);
  gPinParts = (PinPart *)p; p += sizeof(PinPart) * (PIN_PART_COUNT + 1);
  gPinCircles = (PinCircle *)p;
  memset(st, 0, stateBytes);
  gfx->fillScreen(C_BLACK);
  flushSync();
  pinAudioEngineStart();
  pinBoot();
  pinImuInit();
  gPinTDown = false; gPinSimDown = false; gPinTMiss = 0; gPinTLastSeen = 0; pinFastDropHeld = false; gPinTitleUiHeld = false;
  sPinPwrPrev = false; sPinPwrTapPending = false; sPinPwrDownAt = 0; sPinPwrTapAt = 0;
  gPinNextFrameUs = micros();
  gPinFrameCount = 0; gPinLastRenderUs = 0; gPinLastPushUs = 0;
  brightnessDimmed = false;
  boardBrightness(brightnessForcedValue() > 0 ? brightnessForcedValue() : userBrightness);
  Serial.printf("[pin] init ok fb=%p state=%p heap int=%u psram=%u\n", gPinFb, gPinStateMem,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void pinballGameExit() {
  if (!gPinActive && !gPinFb && !gPinStateMem && !gPinViewMem) return;
  const bool wasDown = gPinTDown || gPinSimDown;
  gPinActive = false;
  gPinNeedInit = false;
  gPinTDown = false; gPinSimDown = false; gPinTMiss = 0; pinFastDropHeld = false; gPinTitleUiHeld = false;
  pinAudioEngineStop();
  for (int i = 0; i < 6; i++) pinBtn[i] = false;
  pinBtnp2 = false;
  if (gPinFb) { free(gPinFb); gPinFb = nullptr; gPinBg = nullptr; }
  if (gPinStateMem) {
    free(gPinStateMem); gPinStateMem = nullptr;
    gPinPickups = nullptr; gPinParts = nullptr; gPinCircles = nullptr;
  }
  if (gPinViewMem) { free(gPinViewMem); gPinViewMem = nullptr; }
  pinEntryAutoCalPending = false;
  if (!inNav && !cruiseOn) hdSuspend();
  if (wasDown) touchSwallowUntilRelease = true;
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
  Serial.printf("[pin] exit -> standby (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void pinballGameLoop() {
  if (!gPinActive) return;
  if (gPinNeedInit) {
    gPinNeedInit = false;
    pinInitOnce();
    if (!gPinActive) return;
  }
  if (powerConfirmActive() || powerConfirmLongPressTick(millis())) {
    const bool still = powerConfirmTouchTick(millis());
    if (!still) {
      gPinTDown = false; gPinSimDown = false; gPinTMiss = 0;
      pinFastDropHeld = false; gPinTitleUiHeld = false;
      gPinNextFrameUs = micros();
      delay(1);
      return;
    }
    if (powerConfirmNeedsRedraw()) {
      pinPresent();
      powerConfirmClearDirty();
    }
    delay(5);
    return;
  }
  pinPowerExitPoll();
  if (!gPinActive) return;
  const unsigned long nowMs = millis();
  pinTouchPollHardware(nowMs);
  if (!gPinActive) return;
  pinImuTick(nowMs);
  const uint32_t nowUs = micros();
  if ((int32_t)(nowUs - gPinNextFrameUs) >= 0) {
    int steps = 0;
    const uint32_t tu0 = micros();
    while ((int32_t)(nowUs - gPinNextFrameUs) >= 0 && steps < 3) {
      pinReadInputs();
      pinUpdateStep();
      gPinNextFrameUs += 16667U;
      steps++;
    }
    if ((int32_t)(nowUs - gPinNextFrameUs) > 80000) gPinNextFrameUs = nowUs + 16667U;
    const uint32_t updateUs = micros() - tu0;
    const uint32_t td0 = micros();
    pinDrawFrame();
    const uint32_t drawUs = micros() - td0;
    gPinLastRenderUs = updateUs + drawUs;
    pinPresent();
    const float est = (float)(gPinLastRenderUs + gPinLastPushUs) / 16667.0f;
    // 平滑后超过 0.9 时背景迭代自动降到 20（原版 stat(1) 自限流）；避免 50/20 逐帧抖动
    pinCpuEst += ((est > 1.0f ? 1.0f : est) - pinCpuEst) * 0.25f;
    lastUserAt = nowMs;
  }
  // 缩短帧末 delay 过冲（固定 delay(1) + 触摸/IMU 轮询会把 60fps 拉到 ~50fps）
  const int32_t remain = (int32_t)(gPinNextFrameUs - micros());
  if (remain > 1000) delay(1);
  else if (remain > 0) delayMicroseconds(200);
}

// ---------------------------------------------------------------------------
// Debug commands
// ---------------------------------------------------------------------------
static bool pinStrIeq(const char *a, const char *b) {
  if (!a || !b) return false;
  while (*a && *b) {
    char ca = *a++, cb = *b++;
    if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 'a' + 'A');
    if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 'a' + 'A');
    if (ca != cb) return false;
  }
  return *a == 0 && *b == 0;
}
void pinballGameDebugTilt(const char *arg) {
  if (!arg || !*arg) { pinDbgTiltEn = false; pinEvalImuStates(); Serial.println("PINGAMETILT off"); return; }
  if (pinStrIeq(arg, "OFF")) {
    pinDbgTiltEn = false; pinDbgTiltDeg = 0.0f; pinEvalImuStates();
    Serial.println("PINGAMETILT off");
    return;
  }
  if (pinStrIeq(arg, "CLR")) {                      // 调试：清除标零（验证首次自动标零/无零点不偏置）
    pinTiltCalOk = false; pinTiltZeroAng = 0.0f; pinTiltCfgSave();
    pinTiltCurDeg = 0.0f; pinTiltRawDeg = 0.0f; pinYawRate = 0.0f;
    pinTiltAutoMs = 0; pinTiltAutoHas = false;
    pinEntryAutoCalPending = false; pinEntryCalState = 0;
    pinTiltLeftState = pinTiltRightState = pinRotLeftState = pinRotRightState = false;
    Serial.println("PINGAMETILT clr tzOk=0");
    return;
  }
  if (pinStrIeq(arg, "CAL")) {
    // 新标零（XY 平面重力方向）；需圆屏大致竖直，平放会返回 flat=1
    const int r = (gPinActive && gPinFb) ? pinTiltCalibrate(true) : 0;
    if (r == 1) { pinEntryAutoCalPending = false; pinEntryCalState = 2; }   // manual CAL overrides entry auto-cal
    pinEvalImuStates();
    Serial.printf("PINGAMETILT cal ok=%d flat=%d zeroAng=%.1f sens=%d gain=%.2f\n",
                  r == 1, r == -1, pinTiltZeroAng * (180.0f / PIN_PI_F), pinTiltSens, pinTiltSensGain());
    return;
  }
  pinDbgTiltDeg = (float)atof(arg);
  pinDbgTiltEn = true;
  pinEvalImuStates();
  Serial.printf("PINGAMETILT dbg=%.1f tiltL=%d tiltR=%d\n", pinDbgTiltDeg, (int)pinTiltLeftState, (int)pinTiltRightState);
}
void pinballGameDebugGrav(const char *arg) {
  if (!arg || !*arg || pinStrIeq(arg, "OFF")) {
    pinDbgGravEn = false;
    pinImuLastMs = 0;
    Serial.println("PINGAMEGRAV off");
    return;
  }
  float x = 0.0f, y = 0.0f, z = 0.0f;
  if (sscanf(arg, "%f,%f,%f", &x, &y, &z) == 3) {
    pinDbgGravEn = true; pinDbgGravX = x; pinDbgGravY = y; pinDbgGravZ = z;
    pinImuLastMs = 0;
    Serial.printf("PINGAMEGRAV dbg=(%.2f,%.2f,%.2f)\n", x, y, z);
  } else {
    Serial.println("PINGAMEGRAV bad args");
  }
}
void pinballGameDebugRot(const char *arg) {
  if (!arg || !*arg || pinStrIeq(arg, "OFF")) {
    pinDbgRotEn = false; pinDbgRotDps = 0.0f; pinEvalImuStates();
    Serial.println("PINGAMEROT off");
    return;
  }
  pinDbgRotDps = (float)atof(arg);
  pinDbgRotEn = true;
  pinEvalImuStates();
  Serial.printf("PINGAMEROT dbg=%.1f rotL=%d rotR=%d\n", pinDbgRotDps, (int)pinRotLeftState, (int)pinRotRightState);
}
void pinballGameDebugDrop(int on) {
  pinDbgDrop = (on != 0);
  Serial.printf("PINGAMEDROP dbg=%d\n", (int)pinDbgDrop);
}
void pinballGameDebugLevel(int lv) {
  if (!gPinActive || !gPinFb || !gPinCircles) return;
  lv = pinMaxI(1, pinMinI(lv, PIN_LEVEL_MAX));
  pinCurrentLevel = lv;
  pinNewGamePlus = 0;
  pinIsTitleLevel = false;
  pinLevelNextLevel = false;
  pinLevelFinished = false;
  pinGameFinished = false;
  pinLevelFinishedT = 0.0f;
  pinLevelT = 0.5f;
  pinArrowDisabledT = 5.0f;
  pinCirclesNewLevel();
  Serial.printf("PINGAME_LEVEL lv=%d circles=%d boss=%d hp=%d/%d total=%d\n",
                lv, pinCircleCount, (int)pinIsBossLevel, pinBossHealth, pinMaxBossHealth, pinPickupsTotal);
}
void pinballGameResetProgress() {
  // Runtime-only reset for debug/validation: keep the player's NVS record intact and
  // suppress further NVS saves in this session until normal re-entry, WIPE or SAVE.
  pinDebugNoSave = true;
  pinGameTime = 0.0f; pinCurrentLevel = 1; pinNewGamePlus = 0;
  if (gPinActive && gPinFb && gPinCircles) {
    pinIsTitleLevel = true;
    pinIsBossLevel = false;
    pinGameFinished = false;
    pinLevelFinished = false;
    pinLevelNextLevel = false;
    pinLevelFinishedT = 0.0f;
    pinLevelT = 0.0f;
    pinBossHealth = 0; pinMaxBossHealth = 0;
    pinCirclesNewTitleLevel();
  }
  Serial.println("PINGAME_RESET");
  Serial.println("[pin] reset runtime-only (nvs kept)");
}
void pinballGameWipeProgress() {
  Preferences pr;
  pr.begin("roundgames", false);
  const size_t w1 = pr.putFloat("pin_gt", 0.0f);
  const size_t w2 = pr.putInt("pin_lvl", 1);
  const size_t w3 = pr.putInt("pin_ngp", 0);
  pr.end();
  pinballGameResetProgress();
  pinDebugNoSave = false;   // explicit wipe clears the debug sandbox
  Serial.printf("[pin] nvs wipe lvl=1 ngp=0 gt=0 ok=%d\n", (int)(w1 > 0 && w2 > 0 && w3 > 0));
}
void pinballGameDebugNvsRead() {
  Preferences pr;
  pr.begin("roundgames", true);
  const float gt = pr.getFloat("pin_gt", 0.0f);
  const int lv = pr.getInt("pin_lvl", 0);
  const int ngp = pr.getInt("pin_ngp", 0);
  pr.end();
  Serial.printf("PINGAMENVS lvl=%d ngp=%d gt=%.2f\n", lv, ngp, gt);
}
void pinballGameDebugNvsSave(int lv, int ngp, float gt) {
  if (lv < 1) lv = 1; else if (lv > PIN_LEVEL_MAX) lv = PIN_LEVEL_MAX;
  if (ngp < 0) ngp = 0;
  if (!(gt >= 0.0f)) gt = 0.0f;
  pinDebugNoSave = false;   // explicit debug save is not blocked by the RESET sandbox
  pinCurrentLevel = lv; pinNewGamePlus = ngp; pinGameTime = gt; pinNextLevel = lv;
  const bool ok = pinGameSave();
  Serial.printf("PINGAME_NVS_SAVE lvl=%d ngp=%d gt=%.2f ok=%d\n", pinCurrentLevel, pinNewGamePlus, pinGameTime, (int)ok);
}
void pinballGamePrintState() {
  // 4 行状态一次输出（约 1KB）；默认 TX timeout=0 时 HWCDC 发送环满会丢整行，临时放宽
  Serial.setTxTimeoutMs(300);
  Serial.printf("PINGAME active=%d title=%d level=%d next=%d ngp=%d boss=%d bossHP=%d/%d bossLv=%d pickAct=%d pickTot=%d circles=%d cur=%d goal=%d obj=%d lvlT=%.2f lvlFin=%d gameFin=%d lvlNext=%d saved=%.2f\n",
                (int)gPinActive, (int)pinIsTitleLevel, pinCurrentLevel, pinNextLevel, pinNewGamePlus,
                (int)pinIsBossLevel, pinBossHealth, pinMaxBossHealth, pinBossLevel,
                pinPickupsActiveCount, pinPickupsTotal, pinCircleCount,
                pinCurrentCircle, pinGoalCircle, pinObjectiveCircle, pinLevelT,
                (int)pinLevelFinished, (int)pinGameFinished, (int)pinLevelNextLevel, pinGameSaved);
  Serial.printf("PINGAMECAM camA=%.4f camVA=%.5f camS=%.3f camX=%.1f camY=%.1f playerX=%.2f playerY=%.2f playerVX=%.2f playerVY=%.2f arrowDis=%.2f\n",
                pinCamA, pinCamVA, pinCamS, pinCamX, pinCamY,
                pinPlayer.x, pinPlayer.y, pinPlayer.vx, pinPlayer.vy, pinArrowDisabledT);
  Serial.printf("PINGAMEIN btn0=%d btn1=%d btnp2=%d btn3=%d drop=%d touch=%d touchMs=%lu tilt=%.1f zero=%.1f rot=%.1f bias=%.1f tiltL=%d tiltR=%d rotL=%d rotR=%d imu=%d awake=%d rawA=(%.2f,%.2f,%.2f) rawGz=%.2f dbgTilt=%d(%.1f) dbgRot=%d(%.1f) dbgDrop=%d rawTilt=%.1f sens=%d gain=%.2f tzOk=%d dbgGrav=%d(%.2f,%.2f,%.2f) entryCal=%u acPend=%d\n",
                (int)pinBtn[0], (int)pinBtn[1], (int)pinBtnp2, (int)pinBtn[3], (int)pinFastDropHeld,
                (int)gPinTDown, (unsigned long)(gPinTDown ? (millis() - gPinTouchDownAt) : 0UL),
                pinTiltCurDeg, pinTiltZeroAng * (180.0f / PIN_PI_F), pinYawRate, pinYawBias,
                (int)pinTiltLeftState, (int)pinTiltRightState, (int)pinRotLeftState, (int)pinRotRightState,
                (int)pinImuOk, (int)hdAwake, pinImuAx, pinImuAy, pinImuAz, pinImuGz,
                (int)pinDbgTiltEn, pinDbgTiltDeg, (int)pinDbgRotEn, pinDbgRotDps, (int)pinDbgDrop,
                pinTiltRawDeg, pinTiltSens, pinTiltSensGain(), (int)pinTiltCalOk,
                (int)pinDbgGravEn, pinDbgGravX, pinDbgGravY, pinDbgGravZ,
                (unsigned)pinEntryCalState, (int)pinEntryAutoCalPending);
  Serial.printf("PINHUD rot=%.2f arcDeg=%.2f arcLen=%.1f gravityTilt=%.2f cal=%d gameTime=%.2f bossBar=%d,%d,%d,%d bossFill=%d/%d\n",
                pinHudLastRotDeg, pinHudLastArcDeg, 2.0f * PIN_HUD_ARC_R * pinHudLastArcDeg * (PIN_PI_F / 180.0f),
                pinTiltRawDeg, (int)pinTiltCalOk, pinGameTime,
                pinHudBossX0, pinHudBossY0, pinHudBossX1, pinHudBossY1, pinHudBossFill, pinHudBossInnerW);
  Serial.printf("PINGAMEPERF frames=%u renderUs=%u pushUs=%u cpu=%.2f time=%.2f parts=%d heap_int=%u psram=%u audio=%d audBlk=%u audPeak=%u audErr=%u audEv=%u music=%d\n",
                (unsigned)gPinFrameCount, (unsigned)gPinLastRenderUs, (unsigned)gPinLastPushUs,
                pinCpuEst, pinTimeSec, pinPartsNext,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                (int)(sPinAudRunning && sPinAudWanted),
                (unsigned)sPinAudBlocks, (unsigned)sPinAudPeak, (unsigned)sPinAudErr, (unsigned)sPinAudEvents,
                (int)sPinMusPlaying);
  Serial.setTxTimeoutMs(0);
}

