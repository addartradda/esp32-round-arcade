#pragma once
// Birds and Saws (BAS) - native C++ port for ESP32-S3 360x360 round display.
// Original PICO-8 game: https://github.com/yokoboko/bas-pico-8 (bas.p8), CC BY-NC-SA 4.0.
// Rendering: 128x128 indexed framebuffer at native 3x (384x384) centered on a 360x360 screen.
// Controls: touch left half = jump left, touch right half = jump right; double-click power key returns to the menu;
// long-press power key 3 s opens the power-off confirmation dialog.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "../resources/BasGameAssets.h"
#include "../resources/BasAudioAssets.h"

// ---------------------------------------------------------------------------
bool basGameActive();
void basGameStart();
void basGameExit();
void basGameLoop();
void basGameDebugTouch(int x, int y, int down);
void basGamePrintState();
const uint16_t *basGameViewPtr();
void basGamePrepareSnapshot();

// ---------------------------------------------------------------------------
// PICO-8 constants / helpers
// ---------------------------------------------------------------------------
static const int BAS_W = 128;
static const int BAS_H = 128;
static const int BAS_VIEW = 360;
static const int BAS_OX = 0;
static const int BAS_OY = 0;
// 128x128 原生整数 3x = 384x384，居中到 360x360 时左右/上下各裁 12px（4 逻辑像素），
// 屏幕上每个逻辑像素严格 3x3 点对点；圆屏只再裁掉四角。
static const int BAS_SCALE = 3;
static const int BAS_CROP = 12;                 // physical px cropped on each side
static const int BAS_LOG_CROP = BAS_CROP / BAS_SCALE;   // 4 logical px
static const int BAS_LOG_SPAN = 120;            // 360 / 3 visible logical px per axis
static const float BAS_PI_F = 3.14159265358979323846f;

static inline float basFloorF(float v) { return floorf(v); }
static inline float basCeilF(float v) { return ceilf(v); }
static inline float basAbsF(float v) { return fabsf(v); }
static inline float basMinF(float a, float b) { return a < b ? a : b; }
static inline float basMaxF(float a, float b) { return a > b ? a : b; }
static inline int basMinI(int a, int b) { return a < b ? a : b; }
static inline int basMaxI(int a, int b) { return a > b ? a : b; }
static inline float basSinTurns(float t) { return -sinf(t * 2.0f * BAS_PI_F); }   // PICO-8 sin() is inverted (clockwise turns)
static inline float basCosTurns(float t) { return cosf(t * 2.0f * BAS_PI_F); }

// PICO-8 style easing (same formulas as src/util/easing.lua)
static float easingCubicOut(float t, float b, float c, float d) {
  t /= d; t -= 1.0f;
  return c * (t * t * t + 1.0f) + b;
}
static float easingCubicIn(float t, float b, float c, float d) {
  t /= d;
  return c * t * t * t + b;
}
static float easingCubicInOut(float t, float b, float c, float d) {
  t /= (d * 0.5f);
  if (t < 1.0f) return c * 0.5f * t * t * t + b;
  t -= 2.0f;
  return c * 0.5f * (t * t * t + 2.0f) + b;
}

// ---------------------------------------------------------------------------
// Tiny 3x5 uppercase font (PICO-8 print uses a 3x5/4px advance font)
// ---------------------------------------------------------------------------
static uint8_t basGlyphRow(char ch, int row) {
  if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
  switch (ch) {
    case 'A': { static const uint8_t g[5] = {2, 5, 7, 5, 5}; return g[row]; }
    case 'B': { static const uint8_t g[5] = {6, 5, 6, 5, 6}; return g[row]; }
    case 'C': { static const uint8_t g[5] = {3, 4, 4, 4, 3}; return g[row]; }
    case 'D': { static const uint8_t g[5] = {6, 5, 5, 5, 6}; return g[row]; }
    case 'E': { static const uint8_t g[5] = {7, 4, 6, 4, 7}; return g[row]; }
    case 'F': { static const uint8_t g[5] = {7, 4, 6, 4, 4}; return g[row]; }
    case 'G': { static const uint8_t g[5] = {3, 4, 5, 5, 3}; return g[row]; }
    case 'H': { static const uint8_t g[5] = {5, 5, 7, 5, 5}; return g[row]; }
    case 'I': { static const uint8_t g[5] = {7, 2, 2, 2, 7}; return g[row]; }
    case 'J': { static const uint8_t g[5] = {1, 1, 1, 5, 2}; return g[row]; }
    case 'K': { static const uint8_t g[5] = {5, 5, 6, 5, 5}; return g[row]; }
    case 'L': { static const uint8_t g[5] = {4, 4, 4, 4, 7}; return g[row]; }
    case 'M': { static const uint8_t g[5] = {5, 7, 7, 5, 5}; return g[row]; }
    case 'N': { static const uint8_t g[5] = {5, 7, 7, 7, 5}; return g[row]; }
    case 'O': { static const uint8_t g[5] = {2, 5, 5, 5, 2}; return g[row]; }
    case 'P': { static const uint8_t g[5] = {6, 5, 6, 4, 4}; return g[row]; }
    case 'Q': { static const uint8_t g[5] = {2, 5, 5, 7, 3}; return g[row]; }
    case 'R': { static const uint8_t g[5] = {6, 5, 6, 5, 5}; return g[row]; }
    case 'S': { static const uint8_t g[5] = {3, 4, 2, 1, 6}; return g[row]; }
    case 'T': { static const uint8_t g[5] = {7, 2, 2, 2, 2}; return g[row]; }
    case 'U': { static const uint8_t g[5] = {5, 5, 5, 5, 7}; return g[row]; }
    case 'V': { static const uint8_t g[5] = {5, 5, 5, 5, 2}; return g[row]; }
    case 'W': { static const uint8_t g[5] = {5, 5, 7, 7, 5}; return g[row]; }
    case 'X': { static const uint8_t g[5] = {5, 5, 2, 5, 5}; return g[row]; }
    case 'Y': { static const uint8_t g[5] = {5, 5, 2, 2, 2}; return g[row]; }
    case 'Z': { static const uint8_t g[5] = {7, 1, 2, 4, 7}; return g[row]; }
    case '0': { static const uint8_t g[5] = {7, 5, 5, 5, 7}; return g[row]; }
    case '1': { static const uint8_t g[5] = {2, 6, 2, 2, 7}; return g[row]; }
    case '2': { static const uint8_t g[5] = {6, 1, 2, 4, 7}; return g[row]; }
    case '3': { static const uint8_t g[5] = {6, 1, 2, 1, 6}; return g[row]; }
    case '4': { static const uint8_t g[5] = {5, 5, 7, 1, 1}; return g[row]; }
    case '5': { static const uint8_t g[5] = {7, 4, 6, 1, 6}; return g[row]; }
    case '6': { static const uint8_t g[5] = {3, 4, 6, 5, 2}; return g[row]; }
    case '7': { static const uint8_t g[5] = {7, 1, 2, 2, 2}; return g[row]; }
    case '8': { static const uint8_t g[5] = {2, 5, 2, 5, 2}; return g[row]; }
    case '9': { static const uint8_t g[5] = {2, 5, 3, 1, 6}; return g[row]; }
    case '.': { static const uint8_t g[5] = {0, 0, 0, 0, 2}; return g[row]; }
    case ':': { static const uint8_t g[5] = {0, 2, 0, 2, 0}; return g[row]; }
    case '-': { static const uint8_t g[5] = {0, 0, 7, 0, 0}; return g[row]; }
    case '/': { static const uint8_t g[5] = {1, 1, 2, 4, 4}; return g[row]; }
    case '!': { static const uint8_t g[5] = {2, 2, 2, 0, 2}; return g[row]; }
    case '?': { static const uint8_t g[5] = {6, 1, 2, 0, 2}; return g[row]; }
    case ',': { static const uint8_t g[5] = {0, 0, 0, 2, 4}; return g[row]; }
    case '+': { static const uint8_t g[5] = {0, 2, 7, 2, 0}; return g[row]; }
    default: return 0;
  }
}

// ---------------------------------------------------------------------------
// PICO-8 drawing state / primitives
// ---------------------------------------------------------------------------
static uint8_t basPalMap[16];
static bool basPalt[16];
static uint8_t *gBasFb = nullptr;
static uint16_t *gBasViewMem = nullptr;
static float basCamX = 0.0f, basCamY = 0.0f;

static void basResetPal() { for (int i = 0; i < 16; i++) basPalMap[i] = (uint8_t)i; }
// PICO-8 pal({...}) 的表字面量是 1-based 键：键 1..15 对应绘制颜色 1..15，键 16 按 mod16 对应颜色 0。
// 例：game_scene.lua 的 pal({0,1,3,2,5,13,6,8,4,10,11,12,1,14,9,0},0)：
// 颜色1→0、2→1、4→2…（不是常见的 0-based 直映射；此前按 0-based 处理会把紫色背景 2→3 变绿）。
static void basSetPal(const uint8_t p[16]) {
  for (int i = 0; i < 16; i++) {
    const uint8_t v = (i == 0) ? p[15] : p[i - 1];
    basPalMap[i] = (uint8_t)(v & 15);
  }
}
static void basResetPalt() {
  for (int i = 0; i < 16; i++) basPalt[i] = (i == 0);   // PICO-8 default: color 0 transparent
}
static void basPaltSet(int color, bool transparent) {
  if (color >= 0 && color < 16) basPalt[color] = transparent;
}
static inline uint8_t basMapColor(int c) { return basPalMap[c & 15]; }
static inline void basPut(int x, int y, int c) {
  if ((unsigned)x < (unsigned)BAS_W && (unsigned)y < (unsigned)BAS_H) {
    gBasFb[(size_t)y * BAS_W + x] = basMapColor(c);
  }
}
static void basCls(int c = 0) {
  if (!gBasFb) return;
  memset(gBasFb, basMapColor(c), (size_t)BAS_W * BAS_H);
}

static inline int basSheetPix(int sx, int sy) {
  if (sx < 0 || sx >= 128 || sy < 0 || sy >= 128) return 0;
  const uint8_t b = BAS_GFX_NIB[sy * 64 + (sx >> 1)];
  return (sx & 1) ? (b & 15) : (b >> 4);
}

static void basPset(float x, float y, int c) {
  int px = (int)basFloorF(x - basCamX);
  int py = (int)basFloorF(y - basCamY);
  basPut(px, py, c);
}

static void basRectfill(float x0, float y0, float x1, float y1, int c) {
  int ax = (int)basFloorF(x0 - basCamX), bx = (int)basFloorF(x1 - basCamX);
  int ay = (int)basFloorF(y0 - basCamY), by = (int)basFloorF(y1 - basCamY);
  if (ax > bx) { int t = ax; ax = bx; bx = t; }
  if (ay > by) { int t = ay; ay = by; by = t; }
  if (ax < 0) ax = 0;
  if (ay < 0) ay = 0;
  if (bx >= BAS_W) bx = BAS_W - 1;
  if (by >= BAS_H) by = BAS_H - 1;
  if (ax > bx || ay > by) return;
  const uint8_t col = basMapColor(c);
  for (int y = ay; y <= by; y++) memset(gBasFb + (size_t)y * BAS_W + ax, col, (size_t)(bx - ax + 1));
}

static void basLine(float fx0, float fy0, float fx1, float fy1, int c) {
  int x0 = (int)basFloorF(fx0 - basCamX), y0 = (int)basFloorF(fy0 - basCamY);
  int x1 = (int)basFloorF(fx1 - basCamX), y1 = (int)basFloorF(fy1 - basCamY);
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    basPut(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

static void basCircfill(float cx, float cy, float r, int c) {
  if (r < 0.0f) return;
  if (r < 0.5f) { basPset(cx, cy, c); return; }
  const float fx = cx - basCamX, fy = cy - basCamY;
  int y0 = (int)basFloorF(fy - r), y1 = (int)basFloorF(fy + r);
  if (y0 < 0) y0 = 0;
  if (y1 >= BAS_H) y1 = BAS_H - 1;
  const uint8_t col = basMapColor(c);
  for (int y = y0; y <= y1; y++) {
    float dy = (y + 0.5f) - fy;
    float rr = r * r - dy * dy;
    if (rr < 0.0f) continue;
    float half = sqrtf(rr);
    int xa = (int)basFloorF(fx - half + 0.5f);
    int xb = (int)basFloorF(fx + half - 0.5f);
    if (xa < 0) xa = 0;
    if (xb >= BAS_W) xb = BAS_W - 1;
    if (xa <= xb) memset(gBasFb + (size_t)y * BAS_W + xa, col, (size_t)(xb - xa + 1));
  }
}

// spr(n,x,y,sw=1,sh=1,flipx=false) - sw/sh are sprite counts (8px each), flip within region
static void basSpr(int n, float x, float y, int sw = 1, int sh = 1, bool flipx = false) {
  if (!gBasFb) return;
  const int sx0 = (n & 15) * 8;
  const int sy0 = (n >> 4) * 8;
  const int w = sw * 8, h = sh * 8;
  const int dx = (int)basFloorF(x - basCamX), dy = (int)basFloorF(y - basCamY);
  for (int j = 0; j < h; j++) {
    const int py = dy + j;
    if (py < 0 || py >= BAS_H) continue;
    const int sy = sy0 + j;
    if (sy < 0 || sy >= 128) continue;
    for (int i = 0; i < w; i++) {
      const int px = dx + i;
      if (px < 0 || px >= BAS_W) continue;
      const int sx = sx0 + (flipx ? (w - 1 - i) : i);
      if (sx < 0 || sx >= 128) continue;
      const int c = basSheetPix(sx, sy);
      if (basPalt[c & 15]) continue;
      gBasFb[(size_t)py * BAS_W + px] = basMapColor(c);
    }
  }
}

// sspr(sx,sy,sw,sh,dx,dy,dw,dh) - nearest scaled sheet region
static void basSspr(int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh) {
  if (!gBasFb || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
  const int dx0 = dx - (int)basCamX, dy0 = dy - (int)basCamY;
  for (int j = 0; j < dh; j++) {
    int py = dy0 + j;
    if (py < 0 || py >= BAS_H) continue;
    int syy = sy + (int)basFloorF((j + 0.5f) * (float)sh / (float)dh);
    for (int i = 0; i < dw; i++) {
      int px = dx0 + i;
      if (px < 0 || px >= BAS_W) continue;
      int sxx = sx + (int)basFloorF((i + 0.5f) * (float)sw / (float)dw);
      int c = basSheetPix(sxx, syy);
      if (basPalt[c & 15]) continue;
      gBasFb[(size_t)py * BAS_W + px] = basMapColor(c);
    }
  }
}

static void basPrint(const char *s, float x, float y, int col = 6) {
  if (!s) return;
  float cx = x;
  float cy = y;
  const float startX = x;
  for (const char *p = s; *p; p++) {
    char ch = *p;
    if (ch == '\n') { cx = startX; cy += 6.0f; continue; }
    if (ch == '\r') continue;
    if (ch == '^' && p[1]) { p++; continue; }   // ignore P8SCII control prefix
    if (ch == ' ') { cx += 4.0f; continue; }
    int px = (int)basFloorF(cx - basCamX), py = (int)basFloorF(cy - basCamY);
    for (int row = 0; row < 5; row++) {
      uint8_t bits = basGlyphRow(ch, row);
      for (int bit = 0; bit < 3; bit++) {
        if (bits & (4 >> bit)) basPut(px + bit, py + row, col);
      }
    }
    cx += 4.0f;
  }
}

static void basPrintInt(int v, float x, float y, int col = 6) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%d", v);
  basPrint(buf, x, y, col);
}

// ---------------------------------------------------------------------------
// PICO-8 animations
// ---------------------------------------------------------------------------
struct BasAnimDef { uint8_t dur; uint8_t n; const int8_t *frames; };
struct BasAnimSet { BasAnimDef def[4]; int8_t cur; int8_t frame; uint8_t count; int16_t sprite; };

static void basAnimInit(BasAnimSet *a) {
  memset(a, 0, sizeof(*a));
  a->cur = -1; a->frame = 1; a->count = 1; a->sprite = -1;
}
static void basAnimAdd(BasAnimSet *a, int id, int dur, const int8_t *frames, int n) {
  if (id < 0 || id >= 4) return;
  a->def[id].dur = (uint8_t)dur; a->def[id].n = (uint8_t)n; a->def[id].frames = frames;
  if (a->cur < 0) { a->cur = (int8_t)id; a->frame = 1; a->count = 1; a->sprite = frames[0]; }
}
static void basAnimPlay(BasAnimSet *a, int id) {
  if (id < 0 || id >= 4 || a->cur == id) return;
  a->cur = (int8_t)id; a->frame = 1; a->count = 1;
  a->sprite = a->def[id].frames ? a->def[id].frames[0] : -1;
}
static void basAnimUpdate(BasAnimSet *a) {
  if (a->cur < 0) return;
  BasAnimDef &d = a->def[a->cur];
  a->count++;
  if (a->count > d.dur) {
    a->count = 1;
    a->frame++;
    if (a->frame > d.n) a->frame = 1;
  }
  if (d.frames) {
    a->sprite = d.frames[a->frame - 1];
    if (a->sprite < 0) a->cur = -1;
  }
}

// ---------------------------------------------------------------------------
// Game objects (direct port of bas-pico-8 Lua)
// ---------------------------------------------------------------------------
struct BasSaw {
  bool left;
  float x, y;
  float hx, hy, hw, hh;   // hitbox relative to pos
  BasAnimSet anim;
};
struct BasJfx {
  bool rightWall;
  float y;
  BasAnimSet anim;
};
struct BasTile {
  bool used;
  int idx;
  bool hasSaw;
  BasSaw saw;
  bool hasJfx;
  BasJfx jfx;
};
struct BasPlayer {
  bool rightWall;
  bool jumping;
  bool jumpChangesDir;
  int tilePos;
  float jumpTilePos;
  float posx, posy;
  float leftX, rightX, tileHeight, tileOffsetY;
  float jumpSpeed, jumpSpeedWillDie, jumpAmp;
  float hx, hy, hw, hh;
  BasAnimSet anim;
};
struct BasCamera {
  float offset, tracking, trackFaster;
  float y;
};
struct BasTrap {
  float speedStart, speedTop, speedTopThreshold;
  float offset, offsetMin;
  float posx, posy;
  float hx, hy, hw, hh;
  BasAnimSet anim;
};
struct BasScore {
  int score;
  int anim_t;
  float anim_y;
  float x, y;
};
struct BasHighScore {
  int highscore;
  char text[24];
  int width;
  float x, y;
};
struct BasControlsDemo {
  int anim_idx;
  int anim_t;
  int lbtn_pressed, rbtn_pressed;
  float x, y;
  float char_x;
  bool char_flip;
};
struct BasInitialState {
  bool anim;          // hide() started
  bool anim_finished;
  int anim_t;
  float cam_y;
  float y;
  BasHighScore hs;
  BasControlsDemo ctrl;
};
struct BasParticle {
  float x, y, t, die, dx, dy, r;
  bool grav, grow, shrink;
  int c;
};
struct BasCircle { float x, y, r; int d; };
struct BasGameOver {
  int anim_t;
  bool hasScore;
  int score;
  bool highscore;
  float cam_y, player_x, player_y;
  BasParticle parts[16];
  int nparts;
  BasCircle circles[8];
};
struct BasTransition {
  int mode;           // 0 none, 1 start, 2 finish
  float cam_y, y, offset, saw_size;
  int anim_t, anim_d;
  BasAnimSet anim;
};
struct BasScene {
  int state;          // 0 initial, 1 playing, 2 will_die, 3 dead
  int buttons_cooldown;
  bool transition_scene;
  BasPlayer player;
  BasCamera camera;
  BasTrap trap;
  BasScore score;
  bool hasInitial;
  BasInitialState initial;
  BasGameOver over;
  BasTransition trans;
  BasTile tiles[16];
  int ntiles;
};

static struct {
  bool active;
  bool needInit;
  uint32_t rng;
  int highscore;
  int scene;               // 0 splash, 1 game
  // splash
  const char *splash_text;
  int splash_count;
  int splash_fading;
  // game
  BasScene g;
  // exit / pause
  bool paused;
  bool exitHold;
  bool holdPaused;
  unsigned long holdStartMs;
  float holdProgress;
  bool simDown;
  // touch raw state
  bool tDown;
  unsigned long tLastSeen;
  int tMiss;
  int tStartX, tStartY;
  // input edge flags
  bool pendingLeft, pendingRight;
  // scheduling / stats
  uint32_t nextFrameUs;
  uint32_t frameCount;
  uint32_t lastRenderUs;
  uint32_t lastPushUs;
} gBas;

// RNG xorshift32: deterministic, fast, no libc rand locks.
static float basRnd(float v) {
  uint32_t x = gBas.rng;
  if (x == 0) x = 0x9E3779B9U;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  gBas.rng = x;
  return ((float)(x & 0x00FFFFFFU) / 16777216.0f) * v;
}

// ---------------------------------------------------------------------------
// BAS audio engine (PICO-8 SFX/music synth -> 48kHz I2S, runs inside beep task)
// ---------------------------------------------------------------------------
// 原因排查： 初版为了不永久占用内部 RAM，basSfx 是空实现（静音），
// 所以游戏完全没有声音；本引擎复用已有的 beep 任务与 I2S_NUM_0/PA 功放，进入游戏时
// 由 beep 任务切到 48kHz 立体声实时合成（不另建常驻任务），退出时淡出并释放 I2S 通道。
#define BAS_AUD_SR 48000
#define BAS_AUD_CHUNK 240      // 5 ms @48kHz
#define BAS_AUD_SFX_VOICES 2

struct BasAudVoice {
  bool active;
  bool isMusic;
  uint8_t sfx, noteIdx, pitch, wf, vol, eff, prevPitch, prevVol;
  uint32_t noteSamples, notePos;
  float phase;
  uint32_t noise;
};
static BasAudVoice sBasMus[4];
static BasAudVoice sBasSfx[BAS_AUD_SFX_VOICES];
static float sBasFreq[64];
static bool sBasFreqReady = false;

struct BasAudEvent { uint8_t type, a; uint16_t b; };
static BasAudEvent sBasEvQ[16];
static volatile uint8_t sBasEvHead = 0, sBasEvTail = 0;
static volatile bool sBasAudWanted = false;
static volatile bool sBasAudRunning = false;
static volatile uint32_t sBasAudBlocks = 0, sBasAudPeak = 0, sBasAudErr = 0, sBasAudEvents = 0;
static bool sBasMusPlaying = false, sBasMusStopping = false;
static uint8_t sBasMusPattern = 0;
static uint32_t sBasPatternPos = 0, sBasPatternLen = 0;
static float sBasMusGain = 1.0f, sBasMusGainTarget = 1.0f, sBasMusFadeStep = 0.0f;
static uint8_t sBasSfxNext = 0;

static void basAudPushEvent(uint8_t type, uint8_t a, uint16_t b) {
  portENTER_CRITICAL(&mux);
  const uint8_t nt = (uint8_t)((sBasEvTail + 1U) & 15U);
  if (nt != sBasEvHead) {
    sBasEvQ[sBasEvTail].type = type; sBasEvQ[sBasEvTail].a = a; sBasEvQ[sBasEvTail].b = b;
    sBasEvTail = nt;
  }
  portEXIT_CRITICAL(&mux);
}

static inline float basAudFreqAt(float p) {
  if (p < 0.0f) p = 0.0f;
  if (p > 63.0f) p = 63.0f;
  const int i = (int)p;
  if (i >= 63) return sBasFreq[63];
  return sBasFreq[i] + (sBasFreq[i + 1] - sBasFreq[i]) * (p - (float)i);
}

static void basAudLoadNote(BasAudVoice *v, uint8_t sfx, uint8_t idx) {
  const uint16_t w = BAS_SFX_NOTES[sfx][idx & 31];
  v->sfx = sfx; v->noteIdx = idx;
  v->pitch = (uint8_t)(w & 0x3F);
  v->wf = (uint8_t)((w >> 6) & 7);
  v->vol = (uint8_t)((w >> 9) & 7);
  v->eff = (uint8_t)((w >> 12) & 7);
  const uint32_t dur = (uint32_t)(BAS_SFX_SPEED[sfx] + 1U) * 375U;   // (speed+1)/128s @48k
  v->noteSamples = dur ? dur : 375U;
  v->notePos = 0;
}

static void basAudStartVoice(BasAudVoice *v, uint8_t sfx, bool isMusic) {
  memset(v, 0, sizeof(*v));
  v->active = true; v->isMusic = isMusic;
  v->phase = 0.0f;
  v->noise = 0x9E3779B9U ^ ((uint32_t)sfx * 0x85EBCA6BU);
  v->prevPitch = 0; v->prevVol = 0;
  basAudLoadNote(v, sfx, 0);
}

static void basAudStopMusicVoices(void) {
  for (int i = 0; i < 4; i++) sBasMus[i].active = false;
}

static void basAudStartMusicPattern(uint8_t pat) {
  if (pat >= BAS_MUSIC_COUNT) pat = 0;
  sBasMusPattern = pat;
  sBasPatternPos = 0;
  uint32_t len = 0;
  for (int i = 0; i < 4; i++) {
    const uint8_t ch = BAS_MUSIC_CH[pat][i];
    if (ch == 0xFF || ch >= BAS_SFX_COUNT) { sBasMus[i].active = false; continue; }
    basAudStartVoice(&sBasMus[i], ch, true);
    const uint32_t dur = (uint32_t)(BAS_SFX_SPEED[ch] + 1U) * 375U * 32U;
    if (dur > len) len = dur;
  }
  sBasPatternLen = len ? len : (15U * 375U * 32U);
}

static void basAudDrainEvents(void) {
  for (;;) {
    BasAudEvent ev;
    bool has = false;
    portENTER_CRITICAL(&mux);
    if (sBasEvHead != sBasEvTail) {
      ev = sBasEvQ[sBasEvHead];
      sBasEvHead = (uint8_t)((sBasEvHead + 1U) & 15U);
      has = true;
    }
    portEXIT_CRITICAL(&mux);
    if (!has) break;
    sBasAudEvents++;
    if (ev.type == 1 && ev.a < BAS_SFX_COUNT) {
      int slot = -1;
      for (int i = 0; i < BAS_AUD_SFX_VOICES; i++) if (!sBasSfx[i].active) { slot = i; break; }
      if (slot < 0) { slot = sBasSfxNext; sBasSfxNext = (uint8_t)((sBasSfxNext + 1U) % BAS_AUD_SFX_VOICES); }
      basAudStartVoice(&sBasSfx[slot], ev.a, false);
    } else if (ev.type == 2) {
      if (ev.a == 0xFF) {
        if (sBasMusPlaying) {
          if (ev.b == 0) {
            basAudStopMusicVoices();
            sBasMusPlaying = false; sBasMusStopping = false;
            sBasMusGain = 0.0f; sBasMusGainTarget = 0.0f; sBasMusFadeStep = 0.0f;
          } else {
            sBasMusStopping = true;
            sBasMusGainTarget = 0.0f;
            const float n = (float)ev.b * (float)BAS_AUD_SR / 1000.0f;
            sBasMusFadeStep = 1.0f / (n > 1.0f ? n : 1.0f);
          }
        }
      } else {
        basAudStartMusicPattern(ev.a);
        sBasMusPlaying = true; sBasMusStopping = false;
        if (ev.b > 0) {
          sBasMusGain = 0.0f; sBasMusGainTarget = 1.0f;
          const float n = (float)ev.b * (float)BAS_AUD_SR / 1000.0f;
          sBasMusFadeStep = 1.0f / (n > 1.0f ? n : 1.0f);
        } else {
          sBasMusGain = 1.0f; sBasMusGainTarget = 1.0f; sBasMusFadeStep = 0.0f;
        }
      }
    }
  }
}

static inline float basAudVoiceSample(BasAudVoice *v) {
  if (!v->active) return 0.0f;
  if (v->notePos >= v->noteSamples) {
    if (v->noteIdx >= 31) { v->active = false; return 0.0f; }
    v->prevPitch = v->pitch; v->prevVol = v->vol;
    basAudLoadNote(v, v->sfx, (uint8_t)(v->noteIdx + 1));
  }
  const float t = (float)v->notePos / (float)v->noteSamples;
  float pitch = (float)v->pitch;
  float vol = (float)v->vol;
  float freqScale = 1.0f;
  switch (v->eff) {
    case 1:   // slide: pitch + volume interpolate from previous/shadow note
      pitch = (float)v->prevPitch + ((float)v->pitch - (float)v->prevPitch) * t;
      vol = (float)v->prevVol + ((float)v->vol - (float)v->prevVol) * t;
      break;
    case 2: { // vibrato: +-quarter semitone at 8Hz
      const float cyc = (float)v->notePos * (8.0f / (float)BAS_AUD_SR);
      pitch += 0.25f * sinf(cyc * 2.0f * BAS_PI_F);
      break;
    }
    case 3:   // drop: frequency down to 0 over note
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
    if (v->wf == 6) { // noise (white, PICO-8 6 = noise)
      uint32_t x = v->noise;
      x ^= x << 13; x ^= x >> 17; x ^= x << 5;
      v->noise = x;
      out = (float)((int32_t)x) * (1.0f / 2147483648.0f);
    } else {
      const float f = basAudFreqAt(pitch) * freqScale;
      const float p = v->phase;
      switch (v->wf) {
        case 0: // triangle
          out = (p < 0.5f) ? (p * 4.0f - 1.0f) : (3.0f - p * 4.0f);
          break;
        case 5: // organ (PICO-8 waveform 5, femto8 piecewise curve coef 0.5)
          if (p < 0.25f) out = 1.0f - 8.0f * p;
          else if (p < 0.5f) out = -1.0f + 6.0f * (p - 0.25f);
          else if (p < 0.75f) out = 0.5f - 6.0f * (p - 0.5f);
          else out = -1.0f + 8.0f * (p - 0.75f);
          break;
        case 7: { // "ringing sine"/phaser approximation
          const float a = p * 2.0f * BAS_PI_F;
          out = sinf(a + 0.6f * sinf(2.0f * a));
          break;
        }
        default: out = 0.0f; break;
      }
      v->phase = p + f * (1.0f / (float)BAS_AUD_SR);
      if (v->phase >= 1.0f) v->phase -= floorf(v->phase);
    }
    out *= vol * (1.0f / 7.0f);
  }
  v->notePos++;
  return out;
}

static void basAudioRenderBlock(int16_t *stereo, int frames, float masterGain) {
  basAudDrainEvents();
  for (int n = 0; n < frames; n++) {
    if (sBasMusPlaying && sBasMusGain != sBasMusGainTarget) {
      if (sBasMusGain < sBasMusGainTarget) {
        sBasMusGain += sBasMusFadeStep;
        if (sBasMusGain > sBasMusGainTarget) sBasMusGain = sBasMusGainTarget;
      } else {
        sBasMusGain -= sBasMusFadeStep;
        if (sBasMusGain < sBasMusGainTarget) sBasMusGain = sBasMusGainTarget;
      }
      if (sBasMusStopping && sBasMusGain <= 0.0001f) {
        basAudStopMusicVoices();
        sBasMusGain = 0.0f; sBasMusStopping = false; sBasMusPlaying = false;
      }
    }
    float mix = 0.0f;
    if (sBasMusPlaying) {
      for (int i = 0; i < 4; i++) if (sBasMus[i].active) mix += basAudVoiceSample(&sBasMus[i]) * sBasMusGain;
      sBasPatternPos++;
      if (sBasPatternPos >= sBasPatternLen) {
        const uint8_t flags = BAS_MUSIC_FLAGS[sBasMusPattern];
        if (flags & 4) {
          basAudStopMusicVoices();
          sBasMusPlaying = false; sBasMusStopping = false; sBasMusGain = 0.0f; sBasMusGainTarget = 0.0f;
        } else {
          uint8_t np;
          if (flags & 2) {
            int i = (int)sBasMusPattern;
            while (i > 0 && !(BAS_MUSIC_FLAGS[i] & 1)) i--;
            np = (uint8_t)i;
          } else {
            np = (uint8_t)(sBasMusPattern + 1U);
            if (np >= BAS_MUSIC_COUNT) np = 0;
          }
          basAudStartMusicPattern(np);
        }
      }
    }
    for (int i = 0; i < BAS_AUD_SFX_VOICES; i++) if (sBasSfx[i].active) mix += basAudVoiceSample(&sBasSfx[i]);
    mix *= masterGain;
    int v = (int)(mix * 4800.0f);
    if (v > 12000) v = 12000 + (v - 12000) / 4;
    else if (v < -12000) v = -12000 + (v + 12000) / 4;
    if (v > 16000) v = 16000; else if (v < -16000) v = -16000;
    if (speakerMuted) v = 0;
    const uint32_t av = (uint32_t)(v < 0 ? -v : v);
    if (av > sBasAudPeak) sBasAudPeak = av;
    stereo[2 * n] = (int16_t)v;
    stereo[2 * n + 1] = (int16_t)v;
  }
}

static void basAudioServiceRun() {
  sBasAudRunning = true;
  i2s_chan_handle_t tx = nullptr;
  bool ready = false;
  while (sBasAudWanted) {
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    if (i2s_new_channel(&cc, &tx, nullptr) != ESP_OK) { tx = nullptr; delay(25); continue; }
    i2s_std_config_t sc = {};
    sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(BAS_AUD_SR);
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
    Serial.printf("[game] audio start 48k stereo (heap int=%u psram=%u)\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    static int16_t out[BAS_AUD_CHUNK * 2];
    uint32_t blocks = 0;
    for (int bi = 0; bi < 2 && sBasAudWanted; bi++) {   // 10ms fade-in
      basAudioRenderBlock(out, BAS_AUD_CHUNK, (float)(bi + 1) * 0.5f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sBasAudErr++;
      blocks++;
    }
    while (sBasAudWanted) {
      basAudioRenderBlock(out, BAS_AUD_CHUNK, 1.0f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sBasAudErr++;
      blocks++;
    }
    for (int bi = 0; bi < 3; bi++) {                    // 15ms fade-out
      basAudioRenderBlock(out, BAS_AUD_CHUNK, 1.0f - (float)(bi + 1) / 3.0f);
      size_t done = 0;
      i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
      blocks++;
    }
    memset(out, 0, sizeof(out));
    size_t done = 0;
    i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
    delay(15);
    sBasAudBlocks = blocks;
    Serial.printf("[game] audio stop blocks=%u peak=%u err=%u ev=%u\n",
                  (unsigned)sBasAudBlocks, (unsigned)sBasAudPeak, (unsigned)sBasAudErr, (unsigned)sBasAudEvents);
    gpio_set_level((gpio_num_t)PA, 0);
  }
  if (tx) {
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
    tx = nullptr;
  }
  sBasAudRunning = false;
}

static void basAudioEngineStart(void) {
  if (!sBasFreqReady) {
    for (int i = 0; i < 64; i++) sBasFreq[i] = 65.40639f * exp2f((float)i / 12.0f);
    sBasFreqReady = true;
  }
  uint32_t waitMs = 0;
  while (sBasAudRunning && waitMs < 120) { delay(1); waitMs++; }
  portENTER_CRITICAL(&mux);
  sBasEvHead = 0; sBasEvTail = 0;
  portEXIT_CRITICAL(&mux);
  memset(sBasMus, 0, sizeof(sBasMus));
  memset(sBasSfx, 0, sizeof(sBasSfx));
  sBasMusPlaying = false; sBasMusStopping = false;
  sBasMusGain = 1.0f; sBasMusGainTarget = 1.0f; sBasMusFadeStep = 0.0f;
  sBasAudBlocks = 0; sBasAudPeak = 0; sBasAudErr = 0; sBasAudEvents = 0;
  sBasSfxNext = 0;
  sBasAudWanted = true;
  beepKickBasAudio();
}

static void basAudioEngineStop(void) { sBasAudWanted = false; }
static bool basAudioWanted(void) { return sBasAudWanted; }

static void basAudioTriggerSfx(uint8_t id) {
  if (id < BAS_SFX_COUNT) basAudPushEvent(1, id, 0);
}
static void basAudioMusic(int pattern, uint16_t fadeMs) {
  if (pattern < 0) basAudPushEvent(2, 0xFF, fadeMs);
  else basAudPushEvent(2, (uint8_t)pattern, fadeMs);
}
static void basSfx(int id) { basAudioTriggerSfx((uint8_t)id); }

// --- high score persistence (PICO-8 cartdata dget(0)/dset(0,score)) --------
static void basLoadHighScore() {
  Preferences pr;
  pr.begin("roundgames", true);
  gBas.highscore = pr.getInt("bas_hi", 0);
  pr.end();
  if (gBas.highscore < 0) gBas.highscore = 0;
}
static void basSaveHighScore(int v) {
  gBas.highscore = v;
  Preferences pr;
  pr.begin("roundgames", false);
  pr.putInt("bas_hi", v);
  pr.end();
}

// --- animation frame tables -------------------------------------------------
static const int8_t kPlayerIdle[] = {0, 2};
static const int8_t kPlayerScared[] = {4};
static const int8_t kPlayerWillDie[] = {10, 12, 14};
static const int8_t kPlayerFlying[] = {6, 8};
static const int8_t kSawSpin[] = {68, 71};
static const int8_t kTrapSpin[] = {74, 77};
static const int8_t kJfxFx[] = {32, 33, 34, 35, 36, -1};
static const int8_t kTransSpin[] = {68, 71};

static const uint8_t kTrapTiles[12] = {122, 123, 124, 125, 123, 124, 125, 123, 124, 125, 123, 126};
static const uint8_t kTrapFills[12] = {112, 113, 113, 113, 113, 113, 113, 113, 113, 113, 113, 114};

// --- forward declarations ---------------------------------------------------
static void basSawInit(BasSaw *s, int idx, float tileW, float tileH);
static void basSawUpdate(BasSaw *s);
static void basSawDraw(BasSaw *s);
static void basJfxInit(BasJfx *j, bool rightWall, float y);
static void basJfxUpdate(BasJfx *j);
static void basJfxDraw(BasJfx *j);
static void basPlayerInit(BasPlayer *p, float tileH, int initialRightWall);
static void basPlayerUpdate(BasPlayer *p, bool hasAction, int actionRight, float trapY, bool willDie);
static void basPlayerDraw(BasPlayer *p);
static void basTrapInit(BasTrap *t);
static void basTrapUpdate(BasTrap *t, float cameraY, int score, bool isDead);
static void basTrapDraw(BasTrap *t);
static void basCameraInit(BasCamera *c, float playerY);
static void basCameraUpdate(BasCamera *c, float playerY);
static void basScoreInit(BasScore *s);
static void basScoreUpdate(BasScore *s, float camY, bool jumped);
static void basScoreDraw(BasScore *s);
static void basHighScoreInit(BasHighScore *h);
static void basHighScoreUpdate(BasHighScore *h, float camY);
static void basHighScoreDraw(BasHighScore *h);
static void basControlsInit(BasControlsDemo *c);
static void basControlsUpdate(BasControlsDemo *c, float posY);
static void basControlsDraw(BasControlsDemo *c);
static void basInitialInit(BasInitialState *in);
static void basInitialUpdate(BasInitialState *in, float camY);
static void basInitialDraw(BasInitialState *in);
static void basOverInit(BasGameOver *o);
static void basOverUpdate(BasGameOver *o, float camY, BasPlayer *p, int score);
static void basOverDraw(BasGameOver *o);
static void basTransInit(BasTransition *tr);
static void basTransStart(BasTransition *tr);
static void basTransUpdate(BasTransition *tr, float camY);
static void basTransDraw(BasTransition *tr);
static void basSceneNew(void);

// --- saw --------------------------------------------------------------------
static void basSawInit(BasSaw *s, int idx, float tileW, float tileH) {
  memset(s, 0, sizeof(*s));
  s->left = basRnd(1.0f) < 0.5f;
  s->x = s->left ? (tileW - 8.0f) : (128.0f - tileW - 16.0f);
  s->y = (float)idx * tileH;
  s->hx = 3; s->hy = 3; s->hw = 16; s->hh = 16;
  basAnimInit(&s->anim);
  basAnimAdd(&s->anim, 0, 3, kSawSpin, 2);
}
static void basSawUpdate(BasSaw *s) { basAnimUpdate(&s->anim); }
static void basSawDraw(BasSaw *s) {
  basPaltSet(11, true);
  basSpr(s->anim.sprite, s->x, s->y, 3, 3, !s->left);
  basResetPalt();
}
static bool basSawCollide(const BasSaw *s, const BasPlayer *p) {
  const float sx = s->x + s->hx, sy = s->y + s->hy, sw = s->hw, sh = s->hh;
  const float px = p->posx + p->hx, py = p->posy + p->hy, pw = p->hw, ph = p->hh;
  return (px + pw > sx) && (py + ph > sy) && (px < sx + sw) && (py < sy + sh);
}

// --- jump effect ------------------------------------------------------------
static void basJfxInit(BasJfx *j, bool rightWall, float y) {
  memset(j, 0, sizeof(*j));
  j->rightWall = rightWall;
  j->y = y;
  basAnimInit(&j->anim);
  basAnimAdd(&j->anim, 0, 3, kJfxFx, 6);
}
static void basJfxUpdate(BasJfx *j) { basAnimUpdate(&j->anim); }
static void basJfxDraw(BasJfx *j) {
  if (j->anim.sprite < 0) return;
  const float x = j->rightWall ? 104.0f : 16.0f;
  basSpr(j->anim.sprite, x, j->y + 4.0f, 1, 2, j->rightWall);
}

// --- player -----------------------------------------------------------------
static void basPlayerInit(BasPlayer *p, float tileH, int initialRightWall) {
  memset(p, 0, sizeof(*p));
  p->rightWall = initialRightWall ? true : false;
  p->leftX = 12.0f; p->rightX = 100.0f; p->tileHeight = tileH; p->tileOffsetY = 4.0f;
  p->tilePos = 1362; p->jumping = false; p->jumpSpeed = 0.08f; p->jumpSpeedWillDie = 0.0042f;
  p->jumpTilePos = 0.0f; p->jumpChangesDir = false; p->jumpAmp = 8.0f;
  p->posx = p->leftX; p->posy = (float)p->tilePos * p->tileHeight + p->tileOffsetY;
  p->hx = 3; p->hy = 1; p->hw = 8; p->hh = 11;
  basAnimInit(&p->anim);
  basAnimAdd(&p->anim, 0, 20, kPlayerIdle, 2);
  basAnimAdd(&p->anim, 1, 1, kPlayerScared, 1);
  basAnimAdd(&p->anim, 2, 3, kPlayerWillDie, 3);
  basAnimAdd(&p->anim, 3, 2, kPlayerFlying, 2);
}
static void basPlayerUpdate(BasPlayer *p, bool hasAction, int actionRight, float trapY, bool willDie) {
  if (hasAction) {
    basSfx(20);
    if (p->jumping) p->tilePos -= 1;
    else p->jumping = true;
    p->jumpTilePos = 0.0f;
    p->jumpChangesDir = (p->rightWall != (actionRight > 0));
    p->rightWall = (actionRight > 0);
  }
  if (p->jumping) {
    const float threshold = p->jumpChangesDir ? -0.7f : -0.275f;
    const float speed = (willDie && p->jumpTilePos < threshold) ? p->jumpSpeedWillDie : p->jumpSpeed;
    p->jumpTilePos = basMaxF(p->jumpTilePos - speed, -1.0f);
    if (p->jumpTilePos <= -1.0f) {
      p->jumping = false;
      p->tilePos -= 1;
      p->jumpTilePos = 0.0f;
    }
  }
  p->posy = ((float)p->tilePos + p->jumpTilePos) * p->tileHeight + p->tileOffsetY;
  if (p->jumping) {
    if (p->jumpChangesDir) {
      const float offset = (p->rightX - p->leftX) * basAbsF(p->jumpTilePos);
      p->posx = p->rightWall ? (p->leftX + offset) : (p->rightX - offset);
    } else {
      const float offset = basSinTurns(p->jumpTilePos / 2.0f) * p->jumpAmp;
      p->posx = p->rightWall ? (p->rightX - offset) : (p->leftX + offset);
    }
  } else {
    p->posx = p->rightWall ? p->rightX : p->leftX;
  }
  if (willDie) basAnimPlay(&p->anim, 2);
  else if (p->jumping) basAnimPlay(&p->anim, 3);
  else if (trapY - p->posy < 28.0f) basAnimPlay(&p->anim, 1);
  else basAnimPlay(&p->anim, 0);
  basAnimUpdate(&p->anim);
}
static void basPlayerDraw(BasPlayer *p) {
  const bool facingLeft = p->jumping ? (!p->rightWall) : p->rightWall;
  basSpr(p->anim.sprite, p->posx, p->posy, 2, 2, facingLeft);
}

// --- trap -------------------------------------------------------------------
static void basTrapInit(BasTrap *t) {
  memset(t, 0, sizeof(*t));
  t->speedStart = 0.5f; t->speedTop = 1.7f - 0.5f;
  t->speedTopThreshold = 200.0f;
  t->offset = 128.0f; t->offsetMin = 120.0f;
  t->posx = 16.0f; t->posy = 32767.0f;
  t->hx = 0; t->hy = 6; t->hw = 95; t->hh = 9;
  basAnimInit(&t->anim);
  basAnimAdd(&t->anim, 0, 3, kTrapSpin, 2);
}
static void basTrapUpdate(BasTrap *t, float cameraY, int score, bool isDead) {
  (void)isDead;
  basAnimUpdate(&t->anim);
  const float speed = basMinF((float)score / t->speedTopThreshold, 1.0f);
  const float shift = t->speedStart + t->speedTop * speed;
  t->posy = basMaxF(basMinF(t->posy - shift, cameraY + t->offset), cameraY + 72.0f);
  t->offset = basMaxF(t->offset - 0.2f, t->offsetMin);
}
static bool basTrapCollide(const BasTrap *t, const BasPlayer *p) {
  const float sx = t->posx + t->hx, sy = t->posy + t->hy, sw = t->hw, sh = t->hh;
  const float px = p->posx + p->hx, py = p->posy + p->hy, pw = p->hw, ph = p->hh;
  return (px + pw > sx) && (py + ph > sy) && (px < sx + sw) && (py < sy + sh);
}
static void basTrapDraw(BasTrap *t) {
  for (int i = 0; i < 4; i++) basSpr(t->anim.sprite, 16.0f + i * 24.0f, t->posy, 3, 3);
  basPaltSet(0, false);
  basPaltSet(11, true);
  for (int i = 1; i <= 12; i++) {
    const float x = 8.0f + i * 8.0f;
    basSpr(kTrapTiles[i - 1], x, t->posy + 16.0f, 1, 1);
    basSpr(kTrapTiles[i - 1], x, t->posy + 16.0f, 1, 1);
    for (int r = 0; r < 4; r++) basSpr(kTrapFills[i - 1], x, t->posy + 24.0f + r * 8.0f, 1, 1);
  }
  basResetPalt();
}

// --- camera -----------------------------------------------------------------
static void basCameraInit(BasCamera *c, float playerY) {
  memset(c, 0, sizeof(*c));
  c->offset = -84.0f; c->tracking = 26.0f; c->trackFaster = 74.0f;
  c->y = playerY + c->offset;
}
static void basCameraUpdate(BasCamera *c, float playerY) {
  float camTracking = c->tracking;
  if (playerY - c->y < c->trackFaster) camTracking /= 2.0f;
  c->y -= (c->y - (playerY + c->offset)) / camTracking;
}

// --- score ------------------------------------------------------------------
static void basScoreInit(BasScore *s) {
  memset(s, 0, sizeof(*s));
  s->score = 0; s->anim_t = 0; s->anim_y = 0.0f;
}
static void basScoreUpdate(BasScore *s, float camY, bool jumped) {
  if (jumped) s->score++;
  char buf[16]; int n = snprintf(buf, sizeof(buf), "%d", s->score);
  const int width = n * 4;
  s->x = 64.0f - basCeilF(width * 0.5f);
  s->y = camY + 4.0f;
  if (s->anim_t < 24) {
    s->anim_t++;
    s->anim_y = 10.0f - easingCubicOut((float)s->anim_t, 0.0f, 10.0f, 24.0f);
  }
}
static void basScoreDraw(BasScore *s) {
  const float y = s->y - s->anim_y;
  char buf[16]; int n = snprintf(buf, sizeof(buf), "%d", s->score);
  const float width = (float)(n * 4);
  basPaltSet(0, false);
  basPaltSet(11, true);
  basRectfill(s->x, y, s->x + width, y + 6.0f, 0);
  basSpr(115, s->x - 8.0f, y, 1, 1, true);
  basSpr(115, s->x + width + 1.0f, y, 1, 1);
  basResetPalt();
  basPrintInt(s->score, s->x + 1.0f, y + 1.0f, 15);
}

// --- high score -------------------------------------------------------------
static void basHighScoreInit(BasHighScore *h) {
  memset(h, 0, sizeof(*h));
  h->highscore = gBas.highscore;
  snprintf(h->text, sizeof(h->text), "best %d", h->highscore);
  h->width = (int)strlen(h->text) * 4;
  h->x = 64.0f - basCeilF(h->width * 0.5f);
  h->y = 0.0f;
}
static void basHighScoreUpdate(BasHighScore *h, float camY) {
  if (h->highscore == 0) return;
  h->y = camY + 54.0f;
}
static void basHighScoreDraw(BasHighScore *h) {
  if (h->highscore == 0) return;
  basPaltSet(0, false);
  basPaltSet(11, true);
  basRectfill(h->x, h->y, h->x + (float)h->width, h->y + 6.0f, 0);
  basSpr(115, h->x - 8.0f, h->y, 1, 1, true);
  basSpr(115, h->x + (float)h->width + 1.0f, h->y, 1, 1);
  basResetPalt();
  basPrint(h->text, h->x + 1.0f, h->y + 1.0f, 15);
}

// --- controls demo ----------------------------------------------------------
struct BasCtrlAnim { float s, c; int d; bool out; int8_t f; bool lb, rb; };
static const BasCtrlAnim kCtrlAnim[] = {
  {0.0f,  0.3f, 14, true,  -1, true,  false},
  {0.3f, -0.3f, 14, false, -1, false, false},
  {0.0f,  0.0f,  8, true,  -1, false, false},
  {0.0f,  0.3f, 14, true,  -1, true,  false},
  {0.3f, -0.3f, 14, false, -1, false, false},
  {0.0f,  0.0f,  8, true,  -1, false, false},
  {0.0f,  0.3f, 14, true,  -1, true,  false},
  {0.3f, -0.3f, 14, false, -1, false, false},
  {0.0f,  0.0f,  8, true,  -1, false, false},
  {0.0f,  1.0f, 24, true,   1, false, true },
  {1.0f,  0.0f, 24, true,  -1, false, false},
  {1.0f, -0.3f, 14, true,  -1, false, true },
  {0.7f,  0.3f, 14, false, -1, false, false},
  {1.0f,  0.0f,  8, true,  -1, false, false},
  {1.0f, -0.3f, 14, true,  -1, false, true },
  {0.7f,  0.3f, 14, false, -1, false, false},
  {1.0f,  0.0f,  8, true,  -1, false, false},
  {1.0f, -0.3f, 14, true,  -1, false, true },
  {0.7f,  0.3f, 14, false, -1, false, false},
  {1.0f,  0.0f,  8, true,  -1, false, false},
  {1.0f, -1.0f, 24, true,   0, true,  false},
  {0.0f,  0.0f, 24, true,  -1, false, false},
};
static const int kCtrlAnimN = (int)(sizeof(kCtrlAnim) / sizeof(kCtrlAnim[0]));

static void basControlsInit(BasControlsDemo *c) {
  memset(c, 0, sizeof(*c));
  c->anim_idx = 0; c->anim_t = 0;
  c->lbtn_pressed = 0; c->rbtn_pressed = 0;
  c->x = 63.0f - basFloorF(38.0f / 2.0f);   // 44
  c->y = 0.0f;
  c->char_x = 0.0f;
  c->char_flip = false;
}
static void basControlsUpdate(BasControlsDemo *c, float posY) {
  c->y = posY + 66.0f;
  BasCtrlAnim anim = kCtrlAnim[c->anim_idx];
  c->anim_t++;
  if (c->anim_t > anim.d / 2 && anim.f >= 0) c->char_flip = anim.f != 0;
  if (c->anim_t >= anim.d) {
    c->anim_idx++;
    c->anim_t = 0;
    if (c->anim_idx >= kCtrlAnimN) c->anim_idx = 0;
    anim = kCtrlAnim[c->anim_idx];
    if (anim.lb) c->lbtn_pressed = 14;
    else if (anim.rb) c->rbtn_pressed = 14;
  } else {
    c->lbtn_pressed = basMaxI(c->lbtn_pressed - 1, 0);
    c->rbtn_pressed = basMaxI(c->rbtn_pressed - 1, 0);
  }
  const BasCtrlAnim &cur = kCtrlAnim[c->anim_idx];
  const float value = cur.out ? easingCubicOut((float)c->anim_t, cur.s, cur.c, (float)cur.d)
                              : easingCubicIn((float)c->anim_t, cur.s, cur.c, (float)cur.d);
  c->char_x = value * (38.0f - 8.0f);
}

static void basCtrlIcon(int kind, float x, float y, int col) {
  // 5x5 mini glyphs: 0 left arrow, 1 right arrow, 2 O button, 3 X button
  static const uint8_t L[5] = {0x04, 0x06, 0x07, 0x06, 0x04};
  static const uint8_t R[5] = {0x01, 0x03, 0x07, 0x03, 0x01};
  static const uint8_t O[5] = {0x0E, 0x11, 0x11, 0x11, 0x0E};
  static const uint8_t X[5] = {0x11, 0x0A, 0x04, 0x0A, 0x11};
  const uint8_t *pat = kind == 0 ? L : kind == 1 ? R : kind == 2 ? O : X;
  for (int row = 0; row < 5; row++) {
    for (int bit = 0; bit < 5; bit++) {
      if (pat[row] & (16 >> bit)) basPset(x + bit, y + row, col);
    }
  }
}

static void basControlsDraw(BasControlsDemo *c) {
  basLine(c->x, c->y, c->x, c->y + 22.0f, 15);
  basLine(c->x + 37.0f, c->y, c->x + 37.0f, c->y + 22.0f, 15);
  basSpr(37, c->x + c->char_x, c->y + 6.0f, 1, 1, c->char_flip);
  const int lcol = c->lbtn_pressed > 0 ? 15 : 13;
  const int rcol = c->rbtn_pressed > 0 ? 15 : 13;
  // left side: arrow + O button, with 1px black shadow (same positions as PICO-8 print calls)
  basCtrlIcon(0, c->x - 3.0f, c->y + 23.0f, 0);
  basCtrlIcon(0, c->x - 3.0f, c->y + 22.0f, lcol);
  basCtrlIcon(2, c->x - 3.0f, c->y + 30.0f, 0);
  basCtrlIcon(2, c->x - 3.0f, c->y + 29.0f, 13);
  // right side: arrow + X button
  basCtrlIcon(1, c->x + 38.0f - 4.0f, c->y + 23.0f, 0);
  basCtrlIcon(1, c->x + 38.0f - 4.0f, c->y + 22.0f, rcol);
  basCtrlIcon(3, c->x + 38.0f - 4.0f, c->y + 30.0f, 0);
  basCtrlIcon(3, c->x + 38.0f - 4.0f, c->y + 29.0f, 13);
}

// --- game initial -----------------------------------------------------------
static void basInitialInit(BasInitialState *in) {
  memset(in, 0, sizeof(*in));
  in->cam_y = 0; in->y = 0; in->anim = false; in->anim_finished = false; in->anim_t = 0;
  basHighScoreInit(&in->hs);
  basControlsInit(&in->ctrl);
}
static void basInitialUpdate(BasInitialState *in, float camY) {
  float offsetY = 0.0f;
  if (in->anim && !in->anim_finished) {
    offsetY = easingCubicInOut((float)in->anim_t, 0.0f, 110.0f, 32.0f);
    in->anim_t++;
    if (in->anim_t > 32) in->anim_finished = true;
  }
  in->cam_y = camY + offsetY;
  basHighScoreUpdate(&in->hs, in->cam_y + in->y);
  basControlsUpdate(&in->ctrl, in->cam_y + in->y);
}
static void basInitialDraw(BasInitialState *in) {
  static const uint8_t animPal[16] = {0, 1, 3, 2, 5, 13, 6, 2, 4, 2, 11, 12, 1, 4, 93, 0};   // 原版 Lua 1-based 表字面量
  if (in->anim) basSetPal(animPal);
  basPaltSet(0, false);
  basPaltSet(11, true);
  basSpr(192, 34.0f, in->cam_y + 18.0f, 8, 4);
  basResetPalt();
  basHighScoreDraw(&in->hs);
  basControlsDraw(&in->ctrl);
  basResetPal();
}

// --- game over --------------------------------------------------------------
static void basOverInit(BasGameOver *o) {
  memset(o, 0, sizeof(*o));
  o->anim_t = 0; o->hasScore = false; o->score = 0; o->highscore = false;
  o->cam_y = 0; o->player_x = 0; o->player_y = 0; o->nparts = 0;
  static const float cx = 63.0f, cy = 38.0f;
  const float cdata[8][4] = {
    {cx,      cy,      28, 16},
    {cx,      cy + 24,  8, 18},
    {cx - 20, cy - 20,  8, 20},
    {cx - 20, cy + 32,  2, 22},
    {cx + 20, cy - 34,  1, 24},
    {cx + 20, cy + 34,  4, 26},
    {cx - 39, cy + 10,  3, 28},
    {cx - 32, cy + 18,  1, 28},
  };
  for (int i = 0; i < 8; i++) {
    o->circles[i].x = cdata[i][0]; o->circles[i].y = cdata[i][1];
    o->circles[i].r = cdata[i][2]; o->circles[i].d = (int)cdata[i][3];
  }
}
static void basOverAddParticle(BasGameOver *o, float x, float y, float die, float dx, float dy,
                               bool grav, bool grow, bool shrink, float r) {
  if (o->nparts >= 16) return;
  BasParticle &p = o->parts[o->nparts++];
  p.x = x; p.y = y; p.t = 0; p.die = die; p.dx = dx; p.dy = dy;
  p.grav = grav; p.grow = grow; p.shrink = shrink; p.r = r; p.c = 0;
}
static void basOverExplode(BasGameOver *o, float x, float y, float r, int num) {
  for (int i = 0; i <= num; i++) {
    basOverAddParticle(o, x, y, 20.0f + basRnd(10.0f), basRnd(2.0f) - 1.0f, basRnd(2.0f) - 1.0f,
                       false, false, true, r);
  }
}
static void basOverUpdate(BasGameOver *o, float camY, BasPlayer *p, int score) {
  o->cam_y = camY;
  o->player_x = p->posx + 8.0f;
  o->player_y = p->posy - camY + 8.0f;
  if (!o->hasScore) {
    o->hasScore = true;
    o->score = score;
    const int oldHigh = gBas.highscore;
    if (score > oldHigh) {
      basSaveHighScore(score);
      o->highscore = (oldHigh != 0);
    } else {
      o->highscore = false;
    }
    basOverExplode(o, p->posx, p->posy, 3.0f, 10);
    basSfx(25);
  }
  // update particles (iterate backwards to remove expired)
  int w = 0;
  static const int ctab[4] = {8, 8, 8, 4};
  for (int i = 0; i < o->nparts; i++) {
    BasParticle p = o->parts[i];
    p.t += 1.0f;
    if (p.t > p.die) continue;
    const float frac = p.t / p.die;
    if (frac < 0.25f) p.c = ctab[0];
    else if (frac < 0.5f) p.c = ctab[1];
    else if (frac < 0.75f) p.c = ctab[2];
    else p.c = ctab[3];
    if (p.grav) p.dy += 0.5f;
    if (p.grow) p.r += 0.1f;
    if (p.shrink) p.r -= 0.1f;
    p.x += p.dx; p.y += p.dy;
    o->parts[w++] = p;
  }
  o->nparts = w;
}
static void basOverDraw(BasGameOver *o) {
  for (int i = 0; i < o->nparts; i++) {
    BasParticle &p = o->parts[i];
    if (p.r <= 1.0f) basPset(p.x, p.y, p.c);
    else basCircfill(p.x, p.y, p.r, p.c);
  }
  o->anim_t = basMinI(o->anim_t + 1, 100);
  for (int i = 0; i < 8; i++) {
    BasCircle &c = o->circles[i];
    const int t = basMinI(o->anim_t, c.d);
    const float x = easingCubicOut((float)t, o->player_x, c.x - o->player_x, (float)c.d);
    const float y = easingCubicOut((float)t, o->player_y, c.y - o->player_y, (float)c.d);
    const float r = easingCubicOut((float)t, 0.0f, c.r, (float)c.d);
    basCircfill(x, o->cam_y + y, r, 8);
    basCircfill(x, o->cam_y + y, r, 8);
  }
  if (o->anim_t >= 10) {
    basPrint("game over", 63.0f - 17.0f, o->cam_y + 38.0f - 8.0f, 2);
    basLine(63.0f - 19.0f, o->cam_y + 38.0f - 8.0f, 63.0f - 19.0f, o->cam_y + 38.0f - 4.0f, 2);
    basLine(63.0f + 19.0f, o->cam_y + 38.0f - 8.0f, 63.0f + 19.0f, o->cam_y + 38.0f - 4.0f, 2);
    if (o->highscore) {
      basPrint("new", 63.0f - 6.0f, o->cam_y + 38.0f + 2.0f, 6);
      basPrint("highscore", 63.0f - 18.0f, o->cam_y + 38.0f + 8.0f, 6);
      char sb[16]; snprintf(sb, sizeof(sb), "%d", o->score);
      basPrint(sb, 64.0f - basFloorF((float)strlen(sb) * 4.0f / 2.0f), o->cam_y + 38.0f + 16.0f, 6);
    } else {
      basPrint("score", 63.0f - 9.0f, o->cam_y + 38.0f + 7.0f, 6);
      char sb[16]; snprintf(sb, sizeof(sb), "%d", o->score);
      basPrint(sb, 64.0f - basFloorF((float)strlen(sb) * 4.0f / 2.0f), o->cam_y + 38.0f + 15.0f, 6);
    }
  }
}

// --- transition -------------------------------------------------------------
static void basTransFinish(BasTransition *tr) {
  basSfx(24);
  tr->mode = 2;
  tr->y = 0.0f;
  tr->anim_t = 0;
}
static void basTransInit(BasTransition *tr) {
  memset(tr, 0, sizeof(*tr));
  tr->cam_y = 0;
  tr->saw_size = 54.0f;
  tr->mode = 0;
  tr->y = 0;
  tr->offset = 128.0f + basCeilF(tr->saw_size / 2.0f);   // 155
  tr->anim_t = 0;
  tr->anim_d = 20;
  basAnimInit(&tr->anim);
  basAnimAdd(&tr->anim, 0, 1, kTransSpin, 2);
  basTransFinish(tr);
}
static void basTransStart(BasTransition *tr) {
  basSfx(23);
  tr->mode = 1;
  tr->y = tr->offset;
  tr->anim_t = 0;
}
static void basTransUpdate(BasTransition *tr, float camY) {
  if (tr->mode == 0) return;
  tr->cam_y = camY;
  basAnimUpdate(&tr->anim);
  tr->anim_t = basMinI(tr->anim_t + 1, tr->anim_d);
  const float e = easingCubicOut((float)tr->anim_t, 0.0f, tr->offset, (float)tr->anim_d);
  if (tr->mode == 1) tr->y = tr->offset - e;
  else tr->y = -e;
  if (tr->anim_t >= tr->anim_d) tr->mode = 0;
}
static void basTransDraw(BasTransition *tr) {
  if (tr->mode == 0) return;
  static const uint8_t zeroPal[16] = {0};
  basSetPal(zeroPal);
  basPaltSet(0, false);
  basPaltSet(11, true);
  basRectfill(0.0f, tr->cam_y + tr->y, 128.0f, tr->cam_y + tr->y + 128.0f, 0);
  const int sx = tr->anim.sprite == 68 ? 32 : 56;
  const float posy = tr->cam_y + tr->y + (tr->mode == 1 ? 0.0f : 116.0f) - basFloorF((tr->saw_size - 12.0f) / 2.0f);
  basSspr(sx, 32, 24, 24, -4, (int)basFloorF(posy), (int)tr->saw_size, (int)tr->saw_size);
  basSspr(sx, 32, 24, 24, 40, (int)basFloorF(posy), (int)tr->saw_size, (int)tr->saw_size);
  basSspr(sx, 32, 24, 24, 80, (int)basFloorF(posy), (int)tr->saw_size, (int)tr->saw_size);
  basResetPalt();
  basResetPal();
}

// --- columns ----------------------------------------------------------------
static void basColumnsShift(BasScene *g, float tileH) {
  for (int i = 0; i < g->ntiles; i++) {
    BasTile &t = g->tiles[i];
    t.idx += 2600;
    if (t.hasSaw) {
      t.saw.y = (float)t.idx * tileH;
    }
    if (t.hasJfx) t.jfx.y = (float)t.idx * tileH;
  }
}
static BasTile *basFindTile(BasScene *g, int idx) {
  for (int i = 0; i < g->ntiles; i++) if (g->tiles[i].used && g->tiles[i].idx == idx) return &g->tiles[i];
  return nullptr;
}
static void basColumnsUpdate(BasScene *g, float tileW, float tileH, float camY, BasPlayer *p, bool hasAction, int actionRight, bool isDead) {
  const int minTile = (int)basFloorF(camY / tileH);
  const int maxTile = (int)basCeilF((camY + 128.0f) / tileH);
  // delete tiles outside visible range
  for (int i = 0; i < g->ntiles; ) {
    BasTile &t = g->tiles[i];
    if (!t.used || t.idx < minTile || t.idx > maxTile) {
      g->tiles[i] = g->tiles[g->ntiles - 1];
      g->ntiles--;
    } else i++;
  }
  for (int i = minTile; i <= maxTile; i++) {
    BasTile *t = basFindTile(g, i);
    if (!t) {
      if (g->ntiles >= 16) continue;
      t = &g->tiles[g->ntiles++];
      memset(t, 0, sizeof(*t));
      t->used = true; t->idx = i;
      if (i < 1358) {
        t->hasSaw = true;
        basSawInit(&t->saw, i, tileW, tileH);
      }
    } else if (t->hasSaw) {
      basSawUpdate(&t->saw);
    }
    if (!isDead) {
      if (t->hasJfx) {
        basJfxUpdate(&t->jfx);
      } else if (hasAction && p->tilePos == i) {
        t->hasJfx = true;
        basJfxInit(&t->jfx, p->posx > 63.0f, (float)i * tileH);
      }
    }
  }
}
static void basColumnsDraw(BasScene *g, float tileW, float tileH) {
  for (int i = 0; i < g->ntiles; i++) {
    BasTile &t = g->tiles[i];
    if (!t.used) continue;
    if (t.hasSaw) basSawDraw(&t.saw);
    if (t.hasJfx) basJfxDraw(&t.jfx);
    const int leftSprite = (t.hasSaw && t.saw.left) ? 66 : 64;
    const int rightSprite = (t.hasSaw && !t.saw.left) ? 66 : 64;
    const float y = (float)t.idx * tileH;
    basSpr(leftSprite, 0.0f, y, 2, 3);
    basSpr(rightSprite, 128.0f - tileW, y, 2, 3, true);
  }
}
static bool basColumnsCollide(BasScene *g, BasPlayer *p) {
  for (int i = 0; i < g->ntiles; i++) {
    BasTile &t = g->tiles[i];
    if (t.used && t.hasSaw && basSawCollide(&t.saw, p)) return true;
  }
  return false;
}
static bool basColumnsWillCollide(BasScene *g, BasPlayer *p) {
  const int target = p->tilePos - 1;
  BasTile *t = basFindTile(g, target);
  return t && t->hasSaw && (t->saw.left != p->rightWall);
}

// --- background (procedural, same result as background.lua tiles) -----------
static void basBackgroundDraw(float camY) {
  const float h = 96.0f;
  const int minTile = (int)basFloorF(camY / h);
  const int maxTile = (int)basCeilF((camY + 128.0f) / h);
  for (int i = minTile; i <= maxTile; i++) {
    const float y = (float)i * h;
    basSpr(136, 32.0f, y, 8, 4);
    basSpr(136, 32.0f, y + 32.0f, 8, 4);
    basSpr(128, 32.0f, y + 64.0f, 8, 4);
  }
}

// --- game scene -------------------------------------------------------------
static void basSceneNew(void) {
  BasScene &g = gBas.g;
  // preserve RNG / highscore in gBas
  memset(&g, 0, sizeof(g));
  g.state = 0;
  g.buttons_cooldown = 0;
  g.transition_scene = false;
  // player init consumes one rnd for right_wall
  basPlayerInit(&g.player, 24.0f, basRnd(1.0f) < 0.5f);
  basCameraInit(&g.camera, g.player.posy);
  basTrapInit(&g.trap);
  basScoreInit(&g.score);
  g.hasInitial = true;
  basInitialInit(&g.initial);
  basOverInit(&g.over);
  basTransInit(&g.trans);
  g.ntiles = 0;
  basAudioMusic(0, 600);   // 原版 music(0,600)：标题/新场景音乐（渐入 600ms）
}

static bool basButtonAction(BasScene *g, int *actionRight) {
  if (g->state == 2 || g->transition_scene) return false;
  if (gBas.pendingLeft) return (*actionRight = -1, true);
  if (gBas.pendingRight) return (*actionRight = 1, true);
  return false;
}

static void basSceneUpdate(void) {
  BasScene &g = gBas.g;
  // PICO-8 btnp edge flags live for exactly one frame.
  const bool btnL = gBas.pendingLeft, btnR = gBas.pendingRight;
  gBas.pendingLeft = false; gBas.pendingRight = false;
  if (g.player.tilePos == -1300 && g.player.jumpTilePos == 0.0f) {
    basColumnsShift(&g, 24.0f);
    g.player.tilePos = 1300;
    g.camera.y += 2600.0f * 24.0f;
    g.trap.posy += 2600.0f * 24.0f;
  }
  bool hasAction = false;
  int actionRight = 0;
  if (!g.transition_scene && g.state != 2) {
    if (btnL) { hasAction = true; actionRight = -1; }
    else if (btnR) { hasAction = true; actionRight = 1; }
  }
  if (g.buttons_cooldown > 0) {
    g.buttons_cooldown--;
    hasAction = false;
  }
  if (g.state == 3 && hasAction) {
    g.transition_scene = true;
    basTransStart(&g.trans);
    return;
  }
  if (g.state != 3) basPlayerUpdate(&g.player, hasAction, actionRight, g.trap.posy, g.state == 2);
  if (g.state != 0) basTrapUpdate(&g.trap, g.camera.y, g.score.score, g.state == 3);
  basCameraUpdate(&g.camera, g.player.posy);
  basColumnsUpdate(&g, 16.0f, 24.0f, g.camera.y, &g.player, hasAction, actionRight, g.state == 3);
  // update state
  if (hasAction && basColumnsWillCollide(&g, &g.player)) {
    g.state = 2;
    basSfx(21);
    basAudioMusic(-1, 300);   // 原版 music(-1,300)
  }
  if (g.state == 0 && hasAction) {
    g.state = 1;
    g.initial.anim = true;
    basAudioMusic(2, 0);      // 原版 music(2)
    basSfx(26);
  } else if (g.state != 3 && (basColumnsCollide(&g, &g.player) || basTrapCollide(&g.trap, &g.player))) {
    if (g.state != 2) basSfx(21);
    basSfx(27);
    g.buttons_cooldown = 22;
    g.state = 3;
    basAudioMusic(-1, 300);   // 原版 music(-1,300)
  }
  if (g.state != 0 && g.state != 3) basScoreUpdate(&g.score, g.camera.y, hasAction);
  if (g.hasInitial && g.initial.anim_finished) g.hasInitial = false;
  if (g.hasInitial) basInitialUpdate(&g.initial, g.camera.y);
  if (g.state == 3) basOverUpdate(&g.over, g.camera.y, &g.player, g.score.score);
  if (g.state == 3 && g.transition_scene && g.trans.mode == 0) {
    basSceneNew();
    return;
  }
  basTransUpdate(&g.trans, g.camera.y);
}

static void basSceneDraw(void) {
  BasScene &g = gBas.g;
  static const uint8_t deadPal[16] = {0, 1, 3, 2, 5, 13, 6, 8, 4, 10, 11, 12, 1, 14, 9, 0};
  basResetPal();
  basResetPalt();
  basCamX = 0.0f; basCamY = 0.0f;
  basCls();
  if (g.state == 3) basSetPal(deadPal);
  basCamX = 0.0f; basCamY = g.camera.y;
  basBackgroundDraw(g.camera.y);
  basColumnsDraw(&g, 16.0f, 24.0f);
  basTrapDraw(&g.trap);
  if (g.state != 0 && g.state != 3) basScoreDraw(&g.score);
  if (g.hasInitial) basInitialDraw(&g.initial);
  if (g.state != 3 && g.trans.anim_t > 0) basPlayerDraw(&g.player);
  basResetPal();
  if (g.state == 3) basOverDraw(&g.over);
  basTransDraw(&g.trans);
  basResetPal();
  basResetPalt();
}

// ---------------------------------------------------------------------------
// Splash scene
// ---------------------------------------------------------------------------
static void basSplashNew(void) {
  gBas.scene = 0;
  gBas.splash_text = "yokoboko";
  gBas.splash_count = 0;
  gBas.splash_fading = 0;
}
static void basSplashUpdate(void) {
  if (gBas.splash_count < 120) {
    gBas.splash_count++;
    if (gBas.splash_count == 120) gBas.splash_fading = 1;
  } else {
    if (gBas.splash_fading > 0) {
      gBas.splash_fading++;
      if (gBas.splash_fading >= 36) gBas.splash_fading = -1;
    }
  }
  if (gBas.splash_fading == -1 && gBas.splash_count == 120) {
    gBas.scene = 1;
    gBas.pendingLeft = false; gBas.pendingRight = false;
    basSceneNew();
  }
}
static int basSplashFadeStep() {
  if (gBas.scene != 0 || gBas.splash_fading <= 0) return 0;
  if (gBas.splash_fading >= 36) return 7;
  if (gBas.splash_fading < 6) return 0;
  return (gBas.splash_fading - 1) / 5;
}
static void basSplashDraw(void) {
  basResetPal(); basResetPalt();
  basCamX = 0.0f; basCamY = 0.0f;
  basCls();
  if (gBas.splash_fading < 0) return;
  const float y = 47.0f;
  basSpr(204, 47.0f, y, 4, 4);
  const int len = (int)strlen(gBas.splash_text);
  basPrint(gBas.splash_text, 63.0f - (float)len * 2.0f, y + 34.0f, 15);
}

// ---------------------------------------------------------------------------
// View presentation (128x128 indexed -> 360x360 RGB565, full-screen nearest)
// ---------------------------------------------------------------------------
static void basBuildPalette(uint16_t out[16], int fadeStep) {
  if (fadeStep <= 0) { memcpy(out, BAS_PAL_RGB565, sizeof(uint16_t) * 16); return; }
  if (fadeStep >= 7) { memset(out, 0, sizeof(uint16_t) * 16); return; }
  const int k = 7 - fadeStep;   // 1..6 of 7 brightness
  for (int i = 0; i < 16; i++) {
    uint16_t c = BAS_PAL_RGB565[i];
    int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    r = r * k / 7; g = g * k / 7; b = b * k / 7;
    out[i] = (uint16_t)((r << 11) | (g << 5) | b);
  }
}

static uint16_t basRow3[BAS_VIEW * BAS_SCALE];   // 3 identical 360px rows (internal RAM)
static uint16_t basStreamPal[16];

// Build gBasViewMem (360x360 RGB565) from the current indexed framebuffer + palette (P screenshot).
static void basBuildViewFromFb(const uint16_t pal[16]) {
  const uint8_t *fb = gBasFb;
  uint16_t *view = gBasViewMem;
  for (int ly = BAS_LOG_CROP; ly < BAS_LOG_CROP + BAS_LOG_SPAN; ly++) {
    const uint8_t *src = fb + (size_t)ly * BAS_W + BAS_LOG_CROP;
    uint16_t *r = basRow3;
    for (int i = 0; i < BAS_LOG_SPAN; i++) {
      const uint16_t c = pal[src[i]];
      r[0] = c; r[1] = c; r[2] = c;
      r += 3;
    }
    memcpy(basRow3 + BAS_VIEW, basRow3, BAS_VIEW * sizeof(uint16_t));
    memcpy(basRow3 + BAS_VIEW * 2, basRow3, BAS_VIEW * sizeof(uint16_t));
    const int y0 = (ly - BAS_LOG_CROP) * BAS_SCALE;
    memcpy(view + (size_t)y0 * BAS_VIEW, basRow3, sizeof(basRow3));
  }
}

// Stream one physical row directly into the QSPI DMA buffer (already byte-swapped for the LCD):
// physical px = logical 4..123, each logical pixel 3x3 (native 128x128 @ 3x = 384x384, center 360).
static void basStreamFillRow(uint16_t *dstSwapped, int py, int w, void *ctx) {
  (void)ctx;
  int ly = BAS_LOG_CROP + py / BAS_SCALE;
  if (ly >= BAS_W) ly = BAS_W - 1;
  const uint8_t *src = gBasFb + (size_t)ly * BAS_W + BAS_LOG_CROP;
  const int span = w / 3;
  for (int i = 0; i < span && i < BAS_LOG_SPAN; i++) {
    const uint16_t v = basStreamPal[src[i]];
    const uint16_t s = (uint16_t)((v >> 8) | (v << 8));   // LCD wants high byte first
    dstSwapped[0] = s; dstSwapped[1] = s; dstSwapped[2] = s;
    dstSwapped += 3;
  }
}

void basGamePrepareSnapshot() {
  if (!gBas.active || !gBasFb) return;
  // 360×360 截图缓冲只给串口 'P' 截图用，改为按需分配（进入游戏只需 16KB 索引帧缓冲，
  // 不再要求 253KB 连续 PSRAM，避免长时间使用后 PSRAM 碎片化导致进入游戏静默失败）。
  if (!gBasViewMem) gBasViewMem = (uint16_t *)ps_malloc((size_t)BAS_VIEW * BAS_VIEW * sizeof(uint16_t));
  if (!gBasViewMem) { Serial.println("[game] snapshot view alloc failed (ignore)"); return; }
  uint16_t pal[16];
  basBuildPalette(pal, basSplashFadeStep());
  basBuildViewFromFb(pal);
}

static void basPresent(void) {
  if (!gBasFb) return;
  const uint32_t t0 = micros();
  basBuildPalette(basStreamPal, basSplashFadeStep());
  // Normal gameplay: stream rows from the small internal 16KB indexed framebuffer straight into
  // QSPI DMA buffers, overlapping CPU palette expansion with panel transfer (no PSRAM frame copy).
  const uint32_t t1 = micros();
  fastPushStreamRows(0, 0, BAS_VIEW, BAS_VIEW, basStreamFillRow, nullptr);
  gBas.lastRenderUs = t1 - t0;
  gBas.lastPushUs = micros() - t1;
  gBas.frameCount++;
}

// ---------------------------------------------------------------------------
// Input / exit (double-click physical power key)
// ---------------------------------------------------------------------------
static void basOnTouchDown(int lx, int ly) {
  gBas.tDown = true;
  gBas.tStartX = lx; gBas.tStartY = ly;
  // PICO-8 buttons: left half = button 0, right half = button 1 (jump on touchdown)
  if (lx < 233) gBas.pendingLeft = true;
  else gBas.pendingRight = true;
}

static void basOnTouchMove(int lx, int ly) {
  (void)lx; (void)ly;
}

static void basOnTouchUp(void) {
  if (!gBas.tDown) return;
  gBas.tDown = false;
}

static bool sBasPwrPrev = false, sBasPwrTapPending = false;
static unsigned long sBasPwrDownAt = 0, sBasPwrTapAt = 0;

static bool basPowerTapEvent(unsigned long now) {
  if (sBasPwrTapPending && (uint32_t)(now - sBasPwrTapAt) <= 450UL) {
    sBasPwrTapPending = false;
    return true;
  }
  sBasPwrTapPending = true;
  sBasPwrTapAt = now;
  return false;
}

// 游戏中双击实体电源键退出（单击/长按忽略；全局菜单/长按关机仍被游戏独占循环屏蔽）
static void basPowerExitPoll(void) {
#ifdef BOARD_ROUND_DISPLAY
  const unsigned long now = millis();
  const bool down = digitalRead(BOARD_POWER_KEY_PIN) == LOW;
  if (down && !sBasPwrPrev) sBasPwrDownAt = now;
  if (!down && sBasPwrPrev) {
    const unsigned long dur = now - sBasPwrDownAt;
    if (dur >= KEY_TAP_MIN_MS && dur <= 600UL) {
      if (basPowerTapEvent(now)) {
        Serial.println("[game] power double-click -> exit");
        sBasPwrPrev = false;
        basGameExit();
        return;
      }
    } else {
      sBasPwrTapPending = false;
    }
  }
  if (sBasPwrTapPending && (uint32_t)(now - sBasPwrTapAt) > 450UL) sBasPwrTapPending = false;
  sBasPwrPrev = down;
#endif
}

void basGameDebugPowerTap() {
  if (!gBas.active) return;
  if (basPowerTapEvent(millis())) {
    Serial.println("[game] dbg power double-click -> exit");
    basGameExit();
  } else {
    Serial.println("[game] dbg power tap 1/2");
  }
}

static void basTouchPollHardware(unsigned long now) {
  static unsigned long lastPoll = 0;
  if (now - lastPoll < 5UL) return;
  lastPoll = now;
  if (gBas.simDown) return;
  if (!touchOK) return;
  if (touchSwallowUntilRelease) {   // 长按 blogo 启动时手指未抬起，吞掉本次触摸直到松手
    int16_t sx[2] = {0}, sy[2] = {0};
    touchIrq = false;
    if (touch.getPoint(sx, sy, 1) == 0) touchSwallowUntilRelease = false;
    return;
  }
  if (!gBas.tDown) touchHealthTick(now);
  int16_t x[2] = {0}, y[2] = {0};
  touchIrq = false;
  const uint8_t n = touch.getPoint(x, y, 1);
  if (n > 0) {
    panelPointToLogical(x[0], y[0]);
    lastUserAt = now;
    gBas.tLastSeen = now;
    gBas.tMiss = 0;
    if (!gBas.tDown) {
      basOnTouchDown(x[0], y[0]);
      Serial.printf("[game] touch down log=(%d,%d) %s\n", (int)x[0], (int)y[0], x[0] < 233 ? "LEFT" : "RIGHT");
    } else {
      basOnTouchMove(x[0], y[0]);
    }
  } else if (gBas.tDown) {
    if (++gBas.tMiss >= 3 && now - gBas.tLastSeen >= 25UL) {
      gBas.tMiss = 0;
      Serial.println("[game] touch up");
      basOnTouchUp();
    }
  }
}

void basGameDebugTouch(int x, int y, int down) {
  if (!gBas.active) return;
  if (down) {
    gBas.simDown = true;
    if (!gBas.tDown) {
      lastUserAt = millis(); gBas.tLastSeen = lastUserAt; gBas.tMiss = 0;
      basOnTouchDown(x, y);
      Serial.printf("[game] dbg touch down (%d,%d) %s\n", x, y, x < 233 ? "LEFT" : "RIGHT");
    } else {
      basOnTouchMove(x, y);
    }
  } else {
    gBas.simDown = false;
    if (gBas.tDown) {
      basOnTouchUp();
      Serial.println("[game] dbg touch up");
    }
  }
}

// ---------------------------------------------------------------------------
// Lifecycle / main loop
// ---------------------------------------------------------------------------
bool basGameActive() { return gBas.active; }
const uint16_t *basGameViewPtr() { return gBasViewMem; }

void basGameStart() {
  if (gBas.active) return;
  if (page != 0 || !onWaitScreen || inNav || cruiseOn || sliding || fxOn || callOn || pairOn) {
    Serial.printf("[game] start ignored (not on standby) page=%d wait=%d nav=%d cruise=%d slide=%d fx=%d call=%d pair=%d\n",
                  page, (int)onWaitScreen, (int)inNav, (int)cruiseOn, (int)sliding, (int)fxOn, (int)callOn, (int)pairOn);
    return;
  }
  if (uiLocked) { Serial.println("[game] start ignored (locked)"); return; }
  gBas.active = true;
  gBas.needInit = true;
  gBas.paused = false;
  gBas.exitHold = false; gBas.holdPaused = false; gBas.holdProgress = 0.0f; gBas.holdStartMs = 0;
  gBas.tDown = false; gBas.tMiss = 0; gBas.tLastSeen = 0; gBas.simDown = false;
  gBas.pendingLeft = false; gBas.pendingRight = false;
  gBas.frameCount = 0;
  sBasPwrPrev = false; sBasPwrTapPending = false; sBasPwrDownAt = 0; sBasPwrTapAt = 0;
  lastUserAt = millis();
  bgmRequestStop();
  Serial.printf("[game] start requested (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

static void basInitOnce() {
  // wait any in-flight normal frame push, then clear physical screen black
  if (gBasFb) { free(gBasFb); gBasFb = nullptr; }
  if (gBasViewMem) { free(gBasViewMem); gBasViewMem = nullptr; }
  // 游戏运行只需要 16KB 索引帧缓冲；优先 PSRAM，碎片化失败时回退内部堆，仍失败才放弃并打印原因
  gBasFb = (uint8_t *)ps_malloc((size_t)BAS_W * BAS_H);
  if (!gBasFb) gBasFb = (uint8_t *)heap_caps_malloc((size_t)BAS_W * BAS_H, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!gBasFb) {
    Serial.printf("[game] PSRAM alloc failed fb=%p heap_int=%u psram=%u\n", gBasFb,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    gBas.active = false; gBas.needInit = false;
    drawWaiting(bleConnected ? WAIT_READY : WAIT_NOLINK);
    return;
  }
  // black full-screen base (game then pushes the full 360x360 physical view every frame)
  gfx->fillScreen(C_BLACK);
  flushSync();
  // reset runtime state
  gBas.rng = 0x9E3779B9U;
  basLoadHighScore();
  basSplashNew();
  basResetPal(); basResetPalt();
  basCamX = 0.0f; basCamY = 0.0f;
  gBas.paused = false; gBas.holdPaused = false; gBas.exitHold = false; gBas.holdProgress = 0.0f;
  gBas.nextFrameUs = micros();
  gBas.frameCount = 0; gBas.lastRenderUs = 0; gBas.lastPushUs = 0;
  brightnessDimmed = false;
  boardBrightness(brightnessForcedValue() > 0 ? brightnessForcedValue() : userBrightness);
  basAudioEngineStart();
  Serial.printf("[game] init ok fb=%p view=lazy(serial P only) heap int=%u psram=%u\n", gBasFb,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void basGameExit() {
  if (!gBas.active && !gBasFb && !gBasViewMem) return;
  const bool wasDown = gBas.tDown || gBas.simDown;
  gBas.active = false;
  gBas.needInit = false;
  gBas.paused = false;
  gBas.exitHold = false;
  gBas.holdPaused = false;
  gBas.holdProgress = 0.0f;
  gBas.tDown = false; gBas.simDown = false; gBas.tMiss = 0;
  gBas.pendingLeft = false; gBas.pendingRight = false;
  basAudioEngineStop();
  if (gBasFb) { free(gBasFb); gBasFb = nullptr; }
  if (gBasViewMem) { free(gBasViewMem); gBasViewMem = nullptr; }
  if (wasDown) touchSwallowUntilRelease = true;
  // drop stale BLE messages that queued while game skipped the normal message pump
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
  Serial.printf("[game] exit -> standby (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void basGameLoop() {
  if (!gBas.active) return;
  if (gBas.needInit) {
    gBas.needInit = false;
    basInitOnce();
    if (!gBas.active) return;
  }
  if (powerConfirmActive() || powerConfirmLongPressTick(millis())) {
    const bool still = powerConfirmTouchTick(millis());
    if (!still) {
      gBas.tDown = false; gBas.simDown = false; gBas.tMiss = 0;
      gBas.pendingLeft = false; gBas.pendingRight = false;
      gBas.nextFrameUs = micros();
      delay(1);
      return;
    }
    if (powerConfirmNeedsRedraw()) {
      basPresent();
      powerConfirmClearDirty();
    }
    delay(5);
    return;
  }
  basPowerExitPoll();
  if (!gBas.active) return;
  const unsigned long nowMs = millis();
  basTouchPollHardware(nowMs);
  if (!gBas.active) return;

  const uint32_t nowUs = micros();
  if ((int32_t)(nowUs - gBas.nextFrameUs) >= 0) {
    int steps = 0;
    while ((int32_t)(nowUs - gBas.nextFrameUs) >= 0 && steps < 3) {
      if (!gBas.paused) {
        if (gBas.scene == 0) basSplashUpdate();
        else basSceneUpdate();
      }
      gBas.nextFrameUs += 16667U;
      steps++;
    }
    if ((int32_t)(nowUs - gBas.nextFrameUs) > 80000) gBas.nextFrameUs = nowUs + 16667U;
    if (gBas.scene == 0) basSplashDraw();
    else basSceneDraw();
    basPresent();
    lastUserAt = nowMs;
  }
  delay(1);
}

void basGamePrintState() {
  Serial.printf("GAME active=%d scene=%d splash_count=%d fade=%d state=%d score=%d paused=%d exitHold=%d holdMs=%lu progress=%.2f tiles=%d frames=%u renderUs=%u pushUs=%u heap_int=%u psram=%u audio=%d audBlk=%u audPeak=%u audErr=%u audEv=%u music=%d\n",
                (int)gBas.active, gBas.scene, gBas.splash_count, gBas.splash_fading,
                gBas.scene == 1 ? gBas.g.state : -1, gBas.scene == 1 ? gBas.g.score.score : -1,
                (int)gBas.paused, 0, 0UL, 0.0f,
                gBas.scene == 1 ? gBas.g.ntiles : -1, (unsigned)gBas.frameCount,
                (unsigned)gBas.lastRenderUs, (unsigned)gBas.lastPushUs,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                (int)(sBasAudRunning && sBasAudWanted),
                (unsigned)sBasAudBlocks, (unsigned)sBasAudPeak, (unsigned)sBasAudErr, (unsigned)sBasAudEvents,
                (int)sBasMusPlaying);
}
