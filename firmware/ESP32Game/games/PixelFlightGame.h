#pragma once
// Pixel Flight - native C++ flight-combat game for ESP32-S3 360x360 round display.
// Rendering: 180x180 internal framebuffer (2x2 -> 360x360), 5x7 bitmap font, procedural terrain,
// three camera views (CHASE / COCKPIT / TOP).
// Gameplay: IMU tilt control, touch cannon / dodge / lock-on missiles, 6 HP, endless waves,
// power-ups, combos, local high score in NVS. Double-click power returns to the game menu;
// long-press power 3 s opens the power-off confirmation dialog.
// Debug serial commands (USB CDC, development/diagnostics):
// #PF? / #PF status and performance
// #PF,1 / #PF,0 enter / exit game
// #PF,VIEW[,0|1|2] switch camera view
// #PF,DAY,<0|1|2> day / sunset / night
// #PF,WING,<0..2> wingmen count
// #PF,STUNT roll stunt
// #PF,TOUCH,x,y,down simulate touch
// #PFPWR simulate power key short press
// #PF,IMU,GRAV,ax,ay,az / #PF,IMU,CAL / #PF,IMU,CLR / #PF,IMU,0|1 IMU debug
// #PF,HIT / #PF,KILL / #PF,SPAWN / #PF,FOE,... / #PF,EMSL / #PF,RESTART gameplay debug
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <Preferences.h>
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "../resources/PixelFlightAssets.h"
#include "../resources/PixelFlightAudioAssets.h"
#include "../resources/PixelFlightFont57.h"

static_assert(PF_JET_W == 34 && PF_JET_L == 46 && PF_JET_LAYERS == 13, "jet asset geometry changed");

#define PF_W 180
#define PF_H 180
#define PF_VIEW 360
#define PF_CROP 0
#define PF_SPAN 180
#define PF_PI 3.14159265358979323846f
#define PF_TAU 6.28318530717958647692f
#define PF_BIG 1.0e9f
#define PF_ZBIG ((int16_t)32767)   // quantized depth: world units * 16 in int16 ( perf: half z traffic)
#define PF_CLOUD_ALT 40.0f
#define PF_CLOUD_LAYERS 8
#define PF_MAX_HEIGHT 48.0f
#define PF_TRAIL_CAPACITY 160
#define PF_SMOKE_CAPACITY 96
#define PF_WORLD_SIDE 64
#define PF_CLOUD_SIDE 32
#define PF_NOISE_SIDE 16
#define PF_SAMPLE_SHIFT 4
#define PF_PERIOD (PF_WORLD_SIDE << PF_SAMPLE_SHIFT)      // 1024
#define PF_CLOUD_PERIOD (PF_CLOUD_SIDE << PF_SAMPLE_SHIFT) // 512

// ---- 战斗 / IMU 常量（可调手感）----
#define PF_FOE_MAX 6
#define PF_PB_MAX 32
#define PF_EB_MAX 40
#define PF_MSL_MAX 6
#define PF_BOOM_MAX 28
#define PF_DROP_MAX 4
#define PF_POPUP_MAX 6
#define PF_EMSL_MAX 4
#define PF_LOOP_DUR 1.15f
#define PF_LOOP_CD 1.5f
#define PF_BOOST_HOLD_MS 220UL
#define PF_FOE_VOX_MAX 340
#define PF_FOE_SCALE 0.55f
#define PF_PLAYER_MAX_HP 6
#define PF_LEVEL_STEP 10       // "Endless patrol / Level up every 10"：kills/10
#define PF_MSL_START 4
#define PF_MSL_MAX_AMMO 6
#define PF_LOCK_TIME 0.5f
#define PF_MSL_AUTO_DELAY 0.30f  // 满绿锁保持 0.30s 后自动发射追踪导弹（去掉锁定框手动触发）
#define PF_DODGE_CD 1.4f
#define PF_DODGE_INV 0.75f
#define PF_HURT_INV 1.25f
// Line tracer bullets and HUD layout constants.
#define PF_PB_SPEED 380.0f
#define PF_PB_LIFE 0.60f       // 玩家子弹寿命
#define PF_EB_SPEED 120.0f     // 敌弹相对敌机速度（叠加敌机速度）
#define PF_EB_LIFE 1.40f       // 敌弹寿命
#define PF_TRACER_TAIL 0.040f
#define PF_CX 89.5f            // 180x180：圆屏几何中心（360x360 2x2 点对点输出）
#define PF_CY 89.5f
#define PF_SAFE_R 90.0f        // 圆屏安全半径（物理 180px）
#define PF_COCKPIT_TOP 134     // 座舱仪表舱分割线（128 版 92 对应 180 版 134）：视窗 0..133 最大化
#define PF_EDGE_R 83.5f        // 圆屏边缘敌机方位点环半径（始终贴边；点含描边 ≤ r90 安全区）
#define PF_COMPASS_Y 160       // 底部航向罗盘带 y0（y160..175，：宽度缩短 50% → 25×16，x77..101）
#define PF_GAUGE_R 16          // 座舱雷达/姿态仪圆半径放大占满可用仪表区（圆心 (58,155)/(121,155) 贴底边）
#define PF_FRAME_US 40000U     // Frame scheduling step (target ~25 fps)

bool pixelFlightActive();
void pixelFlightStart();
void pixelFlightExit();
void pixelFlightLoop();
void pixelFlightDebugTouch(int x, int y, int down);
void pixelFlightDebugTouchMove(int x, int y);
void pixelFlightDebugPowerTap();
void pixelFlightDebugView(int view);
void pixelFlightDebugDay(int day);
void pixelFlightDebugWing(int wing);
void pixelFlightDebugStunt();
void pixelFlightPrintState();
const uint16_t *pixelFlightViewPtr();
void pixelFlightPrepareSnapshot();
void pixelFlightDebugImuGrav(float ax, float ay, float az);
void pixelFlightDebugImuCal();
void pixelFlightDebugImuClr();
void pixelFlightDebugImuOn(int on);
void pixelFlightDebugHit();
void pixelFlightDebugKill();
void pixelFlightDebugFoeFront(float dist);
void pixelFlightDebugFoeAt(float dist, float relDeg);
void pixelFlightDebugFoeAI(float dist, float relDeg);
void pixelFlightDebugFoeChase(float dist);
void pixelFlightDebugEnemyMissile();
void pixelFlightDebugFoeDump();
void pixelFlightDebugSpawn();
void pixelFlightDebugRestart();

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
static inline float pfClamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float pfMin(float a, float b) { return a < b ? a : b; }
static inline float pfMax(float a, float b) { return a > b ? a : b; }
static inline float pfSign(float v) { return v < 0 ? -1.0f : 1.0f; }
static inline float pfWrapPi(float a) {
  while (a > PF_PI) a -= 2.0f * PF_PI;
  while (a < -PF_PI) a += 2.0f * PF_PI;
  return a;
}
static inline float pfWrapAngle(float angle) {
  return angle - PF_TAU * roundf(angle / PF_TAU);
}
static inline float pfModPos(float v, float m) {
  float r = fmodf(v, m);
  if (r < 0) r += m;
  return r;
}
static inline float pfSmooth(float value) {
  float t = pfClamp(value, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}
static inline float pfFollowStep(float *value, float target, float rate, float dt) {
  *value += (target - *value) * (1.0f - expf(-dt * rate));
  return *value;
}
static inline int pfFloorI(float v) { return (int)floorf(v); }
// Fast float reciprocal (ESP32-S3 FPU has no hardware div: a/b compiles to a slow __divsf3 call).
// Magic-number seed + 2 Newton steps: ~1e-5 relative error, fine for pixel projection.
static inline float pfRecip(float x) {
  union { float f; uint32_t i; } u;
  u.f = x;
  u.i = 0x7EF311C3u - u.i;
  float y = u.f;
  y = y * (2.0f - x * y);
  y = y * (2.0f - x * y);
  return y;
}
static inline int16_t pfZq(float depth) {
  float v = depth * 16.0f;
  if (v > 32766.0f) return 32766;
  if (v < -32767.0f) return -32767;
  return (int16_t)(int)(v + (v >= 0.0f ? 0.5f : -0.5f));
}
static inline uint32_t pfHash8(uint32_t value) {
  uint32_t h = (value ^ (value >> 13)) * 0x5bd1e995u;
  h ^= h >> 15;
  h = h * 0x2c1b3c6du;
  return (h >> 24) & 0xFFu;
}
static inline uint16_t pfRgb565(int r, int g, int b) {
  if (r < 0) r = 0; else if (r > 255) r = 255;
  if (g < 0) g = 0; else if (g > 255) g = 255;
  if (b < 0) b = 0; else if (b > 255) b = 255;
  return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
static inline uint16_t pfBlend565(uint16_t bg, uint16_t fg, float amount) {
  if (amount <= 0.001f) return bg;
  if (amount >= 0.999f) return fg;
  int br = (bg >> 11) & 31, bgc = (bg >> 5) & 63, bb = bg & 31;
  int fr = (fg >> 11) & 31, fgc = (fg >> 5) & 63, fb = fg & 31;
  float dr = (float)(fr - br) * amount, dg = (float)(fgc - bgc) * amount, db = (float)(fb - bb) * amount;
  int r = br + (int)(dr + (dr >= 0.0f ? 0.5f : -0.5f));
  int g = bgc + (int)(dg + (dg >= 0.0f ? 0.5f : -0.5f));
  int b = bb + (int)(db + (db >= 0.0f ? 0.5f : -0.5f));
  if (r < 0) r = 0; else if (r > 31) r = 31;
  if (g < 0) g = 0; else if (g > 63) g = 63;
  if (b < 0) b = 0; else if (b > 31) b = 31;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// ---------------------------------------------------------------------------
// World state (generated at game start, PSRAM)
// ---------------------------------------------------------------------------
static bool gPfActive = false, gPfNeedInit = false;
static bool gPfTDown = false, gPfSimDown = false, gPfTouchActive = false;
static int16_t gPfTouchGX = 64, gPfTouchGY = 64;
static uint8_t gPfTMiss = 0;
static unsigned long gPfTLastSeen = 0;
static uint16_t *pfFb = nullptr;         // 128x128 RGB565 (PSRAM)
static int16_t *pfZ = nullptr;           // 128x128 depth*16 (PSRAM, 32KB)
static uint8_t *pfCov = nullptr;         // 128x128 sprite coverage mask (PSRAM)
static uint8_t *pfLevels = nullptr;      // 64x64 heights
static uint8_t *pfMats = nullptr;        // 64x64 materials
static uint8_t *pfClouds = nullptr;      // 32x32 cloud density/rank
static uint8_t *pfNoise = nullptr;       // 16x16 noise
static uint16_t *pfRollTmp = nullptr;    // 128x128 roll remap scratch (PSRAM)
static uint16_t *pfViewMem = nullptr;    // 360x360 snapshot (lazy, PSRAM)
static int16_t pfCols[PF_W];             // terrain column top edge (ground only)
static int16_t pfColsAll[PF_W];          // topmost filled y incl. clouds (any-surface occlusion)
static float pfSpawn[2] = {512.0f, 512.0f};
static uint16_t pfStatRows = 0, pfStatSamples = 0;

static uint32_t pfNextFrameUs = 0, pfLastAdvanceUs = 0;
static uint32_t pfFrames = 0, pfLastRenderUs = 0, pfLastPushUs = 0;
static float pfFps = 0.0f;
static uint32_t pfFpsFrames = 0, pfFpsAt = 0;

static inline int pfGroundIndex(int x, int y) {
  return (((y >> PF_SAMPLE_SHIFT) & (PF_WORLD_SIDE - 1)) << 6) |
         ((x >> PF_SAMPLE_SHIFT) & (PF_WORLD_SIDE - 1));
}
static inline uint8_t pfWorldHeight(int x, int y) { return pfLevels[pfGroundIndex(x, y)]; }
static inline uint8_t pfWorldMaterial(int x, int y) { return pfMats[pfGroundIndex(x, y)]; }
static inline uint8_t pfWorldCloud(int x, int y) {
  int ix = (x >> PF_SAMPLE_SHIFT) & (PF_CLOUD_SIDE - 1);
  int iy = (y >> PF_SAMPLE_SHIFT) & (PF_CLOUD_SIDE - 1);
  return pfClouds[iy * PF_CLOUD_SIDE + ix];
}
static inline uint8_t pfWorldNoiseAt(int x, int y) {
  // shift = trailing_zeros(256/16) = 4
  int ix = (x >> 4) & (PF_NOISE_SIDE - 1);
  int iy = (y >> 4) & (PF_NOISE_SIDE - 1);
  return pfNoise[iy * PF_NOISE_SIDE + ix];
}

struct PfRng { uint32_t s; };
static float pfRngNext(PfRng *r) {
  r->s += 0x6d2b79f5u;
  uint32_t t = (r->s ^ (r->s >> 15)) * (1u | r->s);
  t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
  uint32_t v = (t ^ (t >> 14)) >> 16;
  return (float)v / 65536.0f;
}

static void pfGenerateNoise(PfRng *rng) {
  const int side = PF_NOISE_SIDE;
  const int stride = 256 / side;
  memset(pfNoise, 0, (size_t)side * side);
  for (int i = 0; i < 256 * 256; i++) {
    float rv = pfRngNext(rng) * 256.0f;
    int value = (int)rv & 0xFF;
    int x = i & 255, y = i >> 8;
    if (x % stride == 0 && y % stride == 0) pfNoise[(y / stride) * side + (x / stride)] = (uint8_t)value;
  }
}

static void pfOctave(float *field, int side, int cell, float amplitude, PfRng *rng, float *lattice, float *blend) {
  int count = side / cell;
  for (int i = 0; i < count * count; i++) lattice[i] = pfRngNext(rng);
  for (int x = 0; x < side; x++) {
    float f = (float)(x % cell) / (float)cell;
    blend[x] = f * f * (3.0f - 2.0f * f);
  }
  for (int y = 0; y < side; y++) {
    int a = (y / cell) * count;
    int b = (((y / cell) + 1) % count) * count;
    for (int x = 0; x < side; x++) {
      int i = x / cell;
      int j = (i + 1) % count;
      float va = lattice[a + i] + (lattice[a + j] - lattice[a + i]) * blend[x];
      float vb = lattice[b + i] + (lattice[b + j] - lattice[b + i]) * blend[x];
      field[y * side + x] += amplitude * (va + (vb - va) * blend[y]);
    }
  }
}

static inline int pfIdxWrap(int x, int y, int side) {
  return ((y & (side - 1)) * side) + (x & (side - 1));
}

static bool pfWorldInit() {
  const int side = PF_WORLD_SIDE;
  PfRng rng;
  rng.s = (uint32_t)(7 * 7919 + 13);
  pfGenerateNoise(&rng);

  // ---- elevation ----
  float *elev = (float *)ps_malloc(sizeof(float) * (size_t)side * side);
  float *lattice = (float *)ps_malloc(sizeof(float) * 64 * 64);
  float *blend = (float *)ps_malloc(sizeof(float) * side);
  uint16_t *bins = (uint16_t *)ps_malloc(sizeof(uint16_t) * 1024);
  if (!elev || !lattice || !blend || !bins) {
    if (elev) free(elev);
    if (lattice) free(lattice);
    if (blend) free(blend);
    if (bins) free(bins);
    Serial.println("[pf] world scratch alloc failed");
    return false;
  }
  memset(elev, 0, sizeof(float) * (size_t)side * side);
  static const int cells[6] = {512, 256, 128, 64, 32, 16};
  static const float amps[6] = {0.55f, 1.0f, 0.5f, 0.25f, 0.11f, 0.05f};
  for (int o = 0; o < 6; o++) {
    int cell = cells[o] * side / 1024;
    if (cell < 1) cell = 1;
    pfOctave(elev, side, cell, amps[o], &rng, lattice, blend);
  }
  // sea level (land = 0.33)
  float mn = elev[0], mx = elev[0];
  for (int i = 1; i < side * side; i++) { if (elev[i] < mn) mn = elev[i]; if (elev[i] > mx) mx = elev[i]; }
  float range = pfMax(mx - mn, 1.0f / 256.0f);
  memset(bins, 0, sizeof(uint16_t) * 1024);
  for (int i = 0; i < side * side; i++) {
    elev[i] = (elev[i] - mn) / range;
    int b = (int)(elev[i] * 1023.0f);
    if (b < 0) b = 0; else if (b > 1023) b = 1023;
    bins[b]++;
  }
  float land = 0.33f;
  float target = (1.0f - pfClamp(land, 0.02f, 0.9f)) * (float)(side * side);
  int acc = 0;
  float sea = 1.0f;
  for (int i = 0; i < 1024; i++) {
    acc += bins[i];
    if ((float)acc >= target) { sea = (float)(i + 1) / 1023.0f; break; }
  }
  // fill land / water
  float span = pfMax(1.0f - sea - 0.012f, 0.05f);
  for (int y = 0; y < side; y++) {
    for (int x = 0; x < side; x++) {
      int i = y * side + x;
      int h = (int)pfHash8((uint32_t)i);
      float d = elev[i] - sea;
      uint8_t mat;
      uint8_t height = 0;
      if (d < 0.0f) {
        float depth = -d + ((float)h - 128.0f) * 0.00004f;
        mat = depth > 0.07f ? 0 : depth > 0.03f ? 1 : depth > 0.008f ? 2 : 3;
      } else if (d < 0.012f) {
        mat = h < 34 ? 5 : 4;
      } else {
        float relative = (d - 0.012f) / span;
        int level;
        if (relative < 0.5f) level = 1 + (int)(relative * 16.0f);
        else if (relative < 0.78f) level = 9 + (int)((relative - 0.5f) / 0.07f);
        else level = 13 + (int)((relative - 0.78f) / 0.09f);
        if (level < 0) level = 0; else if (level > 15) level = 15;
        height = (uint8_t)(level <= 8 ? level * 2 : 16 + (level - 8) * 3);
        float gradient = elev[pfIdxWrap(x - 2, y - 2, side)] - elev[pfIdxWrap(x + 2, y + 2, side)];
        bool lit = gradient < -0.007f;
        bool shaded = gradient > 0.007f;
        if (level >= 13) mat = shaded ? 16 : 15;
        else if (level >= 9) mat = lit ? 14 : (shaded || h < 26) ? 13 : 12;
        else if (lit) mat = 8;
        else if (shaded || h < 22) mat = 7;
        else if (h > 240) mat = 8;
        else mat = 6;
      }
      pfLevels[i] = height;
      pfMats[i] = mat;
    }
  }
  // trees
  for (int gy = 0; gy < side; gy += 5) {
    for (int gx = 0; gx < side; gx += 5) {
      int hs = (int)pfHash8((uint32_t)(gy * 977 + gx * 131 + 7));
      int cx = gx + (hs & 3);
      int cy = gy + ((hs >> 2) & 3);
      int i = pfIdxWrap(cx, cy, side);
      if (pfMats[i] < 6 || pfMats[i] > 8 || pfLevels[i] > 14) continue;
      float f = elev[pfIdxWrap(side - 1 - cx + 911, cy + 613, side)];
      float probability = (f - sea) * 30.0f;
      float hv = (float)pfHash8((uint32_t)(i + 99));
      if (probability <= 0.0f || probability * 255.0f < hv) continue;
      int r = 2 + ((hs >> 4) & 1);
      int base = pfLevels[i];
      for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
          float distance = sqrtf((float)(dx * dx + dy * dy));
          if (distance > (float)r + 0.3f) continue;
          int j = pfIdxWrap(cx + dx, cy + dy, side);
          if (pfMats[j] < 4) continue;
          int height = base + 1 + (int)floorf(roundf((1.0f - distance / ((float)r + 0.5f)) * (float)(r + 1)));
          if (height > pfLevels[j]) {
            pfLevels[j] = (uint8_t)height;
            pfMats[j] = distance < 1.1f ? 9 : (distance < (float)r - 0.5f ? 10 : 11);
          }
        }
      }
    }
  }
  free(elev); free(lattice); free(blend); free(bins);

  // ---- spawn ----
  float dirs[8][2];
  for (int i = 0; i < 8; i++) {
    float angle = (float)i * (PF_PI / 4.0f);
    dirs[i][0] = floorf(cosf(angle) * 120.0f);
    dirs[i][1] = floorf(sinf(angle) * 120.0f);
  }
  int best = -1;
  pfSpawn[0] = pfSpawn[1] = 512.0f;
  for (int t = 0; t < 400; t++) {
    int x = (int)(pfRngNext(&rng) * (float)side) << PF_SAMPLE_SHIFT;
    int y = (int)(pfRngNext(&rng) * (float)side) << PF_SAMPLE_SHIFT;
    if (pfWorldMaterial(x, y) > 2) continue;
    int near = 0;
    for (int i = 0; i < 8; i++) if (pfWorldMaterial(x + (int)dirs[i][0], y + (int)dirs[i][1]) >= 4) near++;
    if (near > best && near <= 5) { best = near; pfSpawn[0] = (float)x; pfSpawn[1] = (float)y; }
  }

  // ---- clouds (single group rank 0) ----
  memset(pfClouds, 0, (size_t)PF_CLOUD_SIDE * PF_CLOUD_SIDE);
  const int cloud_side = PF_CLOUD_SIDE;
  int cloud_groups = (50 * cloud_side * cloud_side) / (512 * 512);
  if (cloud_groups < 1) cloud_groups = 1;
  float density_scale = ((float)cloud_side / 512.0f) * sqrtf(50.0f / (float)cloud_groups);
  for (int i = 0; i < cloud_groups; i++) {
    int rank = i & 15;
    float cx = pfRngNext(&rng) * (float)cloud_side;
    float cy = pfRngNext(&rng) * (float)cloud_side;
    float scale = (0.6f + pfRngNext(&rng) * pfRngNext(&rng) * 1.25f) * density_scale;
    float angle = 0.35f + (pfRngNext(&rng) - 0.5f) * 1.3f;
    float sa = sinf(angle), ca = cosf(angle);
    float length = (12.0f + pfRngNext(&rng) * 24.0f) * scale;
    int puffs = 4 + (int)(pfRngNext(&rng) * 7.0f);
    for (int puff = 0; puff < puffs; puff++) {
      float t = (float)puff / (float)(puffs - 1) * 2.0f - 1.0f;
      float px = cx + ca * t * length + (pfRngNext(&rng) - 0.5f) * 9.0f * scale;
      float py = cy + sa * t * length + (pfRngNext(&rng) - 0.5f) * 9.0f * scale;
      float radius = (6.0f + pfRngNext(&rng) * 8.0f) * scale * (1.0f - 0.45f * fabsf(t));
      float thickness = pfClamp(roundf(radius * 0.6f), 2.0f, (float)PF_CLOUD_LAYERS);
      int bound = (int)ceilf(radius);
      float r2 = radius * radius;
      int x = (int)roundf(px);
      int y = (int)roundf(py);
      for (int dy = -bound; dy <= bound; dy++) {
        for (int dx = -bound; dx <= bound; dx++) {
          float d = (float)(dx * dx + dy * dy) / r2;
          if (d > 1.0f) continue;
          int n = (int)floorf(pfMax(roundf(sqrtf(1.0f - d) * thickness), 1.0f));
          int j = pfIdxWrap(x + dx, y + dy, cloud_side);
          if (n > (pfClouds[j] & 15)) pfClouds[j] = (uint8_t)((rank << 4) | n);
        }
      }
    }
  }
  return true;
}

// ---------------------------------------------------------------------------
// Flight model (float translation of flight.rs / simulation.rs / camera.rs)
// ---------------------------------------------------------------------------
struct PfTrailPoint { float p[3]; float born; };
struct PfSmoke { float pos[3], born, size, push[2], strength, life; };
struct PfJet {
  float pos[3];
  float yaw, yawRate, roll, pitch;
  float vel[2];
  float stunt, stuntDir, stuntDelay;
  PfTrailPoint trail[2][PF_TRAIL_CAPACITY];
  int trailHead, trailLen;
  float lastTrail[2];
  float load;
};
struct PfControls { bool hasPointer; float pointer[2]; float pointerIdle; bool holding; float holdTime; };
struct PfFoe {
  uint8_t alive, phase;   // 0=standoff attack, 1=head-on/near evade, 2=flee when chased
  uint8_t kind;           // 0=普通, 1=王牌（金涂装/高血量/连发/高分）
  uint8_t dbgHeld;        // 调试悬停靶（不参与 AI 移动/开火/导弹）
  float pos[3];
  float yaw, roll, pitch, speed, speedBase;
  float hp, maxHp;
  float fireCd, breakT, breakDir, age;
  float mslCd, mslAim;    // 敌机导弹冷却 / 锁定进度(0..1)
};
struct PfDrop { uint8_t alive, kind; float pos[3], age; };   // 补给：0=修复(+HP) 1=补弹(+MSL)
struct PfPopup { uint8_t alive; float pos[3], age; char text[10]; uint16_t color; };  // 得分/补给飘字
struct PfBullet { uint8_t alive; float pos[3], prev[3], vel[3]; float life, life0; };
struct PfMissile { uint8_t alive; int target; float pos[3], prev[3], dir[3]; float life, age; };
struct PfEMissile { uint8_t alive, src; float pos[3], prev[3], dir[3]; float speed, life, age; };  // 敌机追踪导弹
struct PfBoom { uint8_t alive; float pos[3]; float age, dur, size; uint16_t color; };
struct PfFlight {
  int count;
  PfJet jets[3];
  PfControls ctl;
  int view; // 0 overhead, 1 chase, 2 cockpit
  float time;
  uint32_t elapsedMs;
  float intro, burn, boost, speed, spread;
  float chase[3], cockpit[3];
  PfSmoke smoke[PF_SMOKE_CAPACITY];
  int smokeHead;
  float follow[3], cameraYaw, chaseYaw, yawDiff, spinCamera;
  float head[2];
  float altitudeGoal, climbVel, climbTilt, floorH, cameraFloor, cameraFix, autoStunt, smokeClock;
  float hintTime;
  int day;
  PfFoe foes[PF_FOE_MAX];
  PfBullet pb[PF_PB_MAX];
  PfBullet eb[PF_EB_MAX];
  PfMissile ms[PF_MSL_MAX];
  PfEMissile emsl[PF_EMSL_MAX];
  PfBoom booms[PF_BOOM_MAX];
  PfDrop drops[PF_DROP_MAX];
  PfPopup popups[PF_POPUP_MAX];
  int level, kills, score, hp, missiles;
  int best;
  int bestScore;
  int combo, maxCombo;         // 连击链（3s 内连续击杀）与本次最高连击
  float comboT;
  uint8_t newBest;             // 本次结算刷新最高分
  float shakeT, shakeDur, shakeAmp;   // 受击/爆炸屏幕震动
  int spawnSeq;                // 后续补充敌机的环绕生成序号
  int lockTarget;              // -1 or foe index
  int gunSide;
  float lockProg;              // 0..1, 1 = green lock
  float lockFullT;             // 满绿锁持续时间（>= PF_MSL_AUTO_DELAY 自动发导弹）
  uint8_t lockFired;           // 本次锁定已自动发射过导弹
  float invulnT, hurtT, dodgeCd, dodgeInvT, gunCd, muzzleT, spawnT, bannerT, aimFlashT;
  // 右半屏上滑 360° 上翻机动（姿态/位置沿竖直圆环运动）
  float loopT, loopDur, loopR, loopCd, loopStart[3], loopFx, loopFy;
  uint8_t loopActive;
  // 敌机导弹 / 锁定与接近告警
  float emLaunchCd, emLock, emDist, emBearing;
  int emLockFoe, emCount, evaded;
  char banner[24];
  float imuTurn, imuPitch;     // smoothed -1..1 inputs
  bool gameOver;
};
// 飞行状态约 19KB（含 3 架飞机尾迹/烟雾），放 PSRAM 并在退出时释放，避免常驻内部 RAM（ 内存预算）。
// 战斗实体并入 PfFlight（同样 PSRAM），不增加常驻内部 RAM。
static PfFlight *gPfFlight = nullptr;
#define pfF (*gPfFlight)
// 同时持久化最高分 pfbscore；均用全局标量，不占 PSRAM
static int gPfBestKills = 0;
static int gPfBestScore = 0;
static void pfLoadBestKills() {
  Preferences pr;
  if (pr.begin("roundgames", true)) {
    gPfBestKills = (int)pr.getUInt("pfbjets", 0);
    gPfBestScore = (int)pr.getUInt("pfbscore", 0);
    pr.end();
  }
  if (gPfBestKills < 0) gPfBestKills = 0;
  if (gPfBestKills > 9999) gPfBestKills = 9999;
  if (gPfBestScore < 0) gPfBestScore = 0;
  if (gPfBestScore > 9999999) gPfBestScore = 9999999;
}
static void pfSaveBestKills(int v) {
  Preferences pr;
  if (pr.begin("roundgames", false)) {
    pr.putUInt("pfbjets", (uint32_t)v);
    pr.end();
  }
}
static void pfSaveBestScore(int v) {
  Preferences pr;
  if (pr.begin("roundgames", false)) {
    pr.putUInt("pfbscore", (uint32_t)v);
    pr.end();
  }
}

// QMI8658 IMU 飞行姿态/标零状态（轻量标量，保留在内部 RAM）
static bool gPfImuOn = true;          // 操控模式：true=IMU 操控+触屏动作键；false= 触屏指针
static bool gPfImuCalOk = false;      // 已标零
static float gPfImuZeroAng = 0.0f;    // 竖直标零：atan2(ay, ax)
static float gPfImuZeroPitch = 0.0f;  // 标零俯仰角 atan2(az, sqrt(ax^2+ay^2))
static float gPfImuBankDeg = 0.0f;    // 当前倾角（右正）
static float gPfImuPitchDeg = 0.0f;   // 当前俯仰物理角（正=原后仰方向； 起映射为俯冲，见 pfImuPoll）
static bool gPfImuDbgEn = false;
static float gPfImuDbgAx = 0.0f, gPfImuDbgAy = 9.8f, gPfImuDbgAz = 0.0f;
static uint32_t gPfImuLastMs = 0, gPfImuAutoMs = 0;
static float gPfImuAutoAng = 0.0f, gPfImuAutoPitch = 0.0f;
static bool gPfImuAutoHas = false;
// 触屏动作（IMU 模式，）：0=无 1=左半屏按住机炮 2=右半屏点按闪避
static bool gPfGunHeld = false;
static uint8_t gPfTouchZone = 0;
// 触屏手势状态（IMU 模式）：左半屏双击=导弹、按住=机枪；右半屏单击=闪避、长按=加速、上滑=360°上翻
static bool gPfBoostHeld = false;
static bool gPfRightGestureUsed = false;   // 本次触摸已触发上滑/长按加速 → 松手不再判闪避
static bool gPfRightSwiped = false;
static unsigned long gPfTouchDownMs = 0;
static int gPfTouchDownGX = 0, gPfTouchDownGY = 0;
static unsigned long gPfLeftLastTapMs = 0;
static int gPfLeftLastTapGX = -999, gPfLeftLastTapGY = -999;
static void pfInputReset() {
  gPfGunHeld = false;
  gPfBoostHeld = false;
  gPfTouchZone = 0;
  gPfRightGestureUsed = false;
  gPfRightSwiped = false;
  gPfTouchDownMs = 0;
  gPfTouchDownGX = 0; gPfTouchDownGY = 0;
  gPfLeftLastTapMs = 0;
  gPfLeftLastTapGX = -999; gPfLeftLastTapGY = -999;
}

// Settings::default()
#define PF_S_SPEED 92.0f
#define PF_S_BOOST 1.8f
#define PF_S_AGILITY 1.25f
#define PF_S_BANK 52.0f
#define PF_S_ALTITUDE 110.0f
#define PF_S_CEILING 300.0f
#define PF_S_CLEARANCE 7.0f
#define PF_S_JET_SCALE 0.6f
#define PF_S_SPREAD 1.0f
#define PF_S_TRANSITION 1.4f
#define PF_S_CAMERA_FOLLOW 0.6f
#define PF_S_CHASE_DISTANCE 2.6f
#define PF_S_CHASE_ANGLE 12.0f
#define PF_S_CHASE_SIZE 0.19f
#define PF_S_AFTERBURNER 1.0f
#define PF_S_CLOUDS 0.45f

static float pfJetPivotX() { return (float)PF_JET_PIVOT_X_Q8 / 256.0f; }
static float pfJetPivotY() { return (float)PF_JET_PIVOT_Y_Q8 / 256.0f; }
static float pfJetPivotZ() { return (float)PF_JET_PIVOT_Z_Q8 / 256.0f; }

static void pfJetSpinAxes(float yaw, float pitch, float roll, float axes[3][3]) {
  float sn = sinf(yaw), cs = cosf(yaw);
  float sr = sinf(roll), cr = cosf(roll);
  float sp = sinf(pitch), cp = cosf(pitch);
  axes[0][0] = cs * cr; axes[0][1] = sn * cr; axes[0][2] = -sr;
  axes[1][0] = sn * cp + cs * sr * sp; axes[1][1] = -cs * cp + sn * sr * sp; axes[1][2] = cr * sp;
  axes[2][0] = cs * sr * cp - sn * sp; axes[2][1] = sn * sr * cp + cs * sp; axes[2][2] = cr * cp;
}
static float pfStuntSpin(const PfJet &j) {
  if (j.stunt < 0.0f || j.stuntDelay > 0.0f) return 0.0f;
  float t = j.stunt;
  float v = t < 0.5f ? (2.0f * t * t) : (1.0f - powf(-2.0f * t + 2.0f, 2.0f) * 0.5f);
  return j.stuntDir * PF_TAU * v;
}
static void pfJetAxes(const PfJet &j, float axes[3][3]) {
  pfJetSpinAxes(j.yaw, j.pitch, j.roll + pfStuntSpin(j), axes);
}
static void pfJetLocal(const PfJet &j, const float local[3], float scale, float out[3]) {
  float axes[3][3];
  pfJetAxes(j, axes);
  for (int i = 0; i < 3; i++)
    out[i] = j.pos[i] + scale * (local[0] * axes[0][i] + local[1] * axes[1][i] + local[2] * axes[2][i]);
}
static void pfJetNozzle(float side, float out[3]) {
  // jet::nozzle: [side*196/100, PIVOT[0]-436/10, 41/10-PIVOT[1]]
  out[0] = side * 1.96f;
  out[1] = pfJetPivotY() - 43.6f;   // fix: 436/10 = 43.6（旧值 4.36 使尾焰/烟雾落在机头，现回到尾喷口）
  out[2] = 4.1f - pfJetPivotZ();
}

static void pfControlsPress() { pfF.ctl.holding = true; pfF.ctl.holdTime = 0.0f; }
static void pfControlsPoint(float x, float y) {
  if (!pfF.ctl.hasPointer || pfF.ctl.pointer[0] != x || pfF.ctl.pointer[1] != y) pfF.ctl.pointerIdle = 0.0f;
  pfF.ctl.hasPointer = true;
  pfF.ctl.pointer[0] = x;
  pfF.ctl.pointer[1] = y;
}
static void pfRoll() {
  PfJet &j0 = pfF.jets[0];
  if (j0.stunt >= 0.0f) return;
  pfF.spinCamera = pfF.cockpit[2] > 0.5f ? 1.0f : 0.0f;
  float dir = j0.yawRate >= 0.0f ? 1.0f : -1.0f;
  for (int i = 0; i < pfF.count; i++) {
    pfF.jets[i].stunt = 0.0f;
    pfF.jets[i].stuntDir = dir;
    pfF.jets[i].stuntDelay = (float)i * 0.16f;
  }
}
static void pfReleasePointer(bool cancelled) {
  if (!cancelled && pfF.ctl.holding && pfF.ctl.holdTime < 0.2f) pfRoll();
  pfF.ctl.holding = false;
}
static void pfSetWingmen(int n) {
  if (n < 0) n = 0; else if (n > 2) n = 2;
  pfF.count = 1 + n;
  for (int i = 1; i < pfF.count; i++) {
    float side = (i == 1) ? -1.0f : 1.0f;
    float local[3];
    local[0] = side * ((float)PF_JET_W * 1.2f * PF_S_JET_SCALE + 2.0f);
    local[1] = -(float)PF_JET_L * 0.74f * PF_S_JET_SCALE;
    local[2] = 0.0f;
    PfJet &nj = pfF.jets[i];
    memset(&nj, 0, sizeof(nj));
    pfJetLocal(pfF.jets[0], local, 1.0f, nj.pos);
    nj.yaw = pfF.jets[0].yaw;
    nj.stunt = -1.0f;
    nj.stuntDir = 1.0f;
    nj.lastTrail[0] = nj.pos[0];
    nj.lastTrail[1] = nj.pos[1];
  }
}

static void pfResetCombat();
static int pfFoeCap();
static bool pfSpawnFoe();
static void pfSpawnInitialFoes();
static void pfCombatUpdate(float dt);
static void pfImuPoll(uint32_t nowMs);
static void pfBuildFoeModel();

static void pfFlightInit() {
  memset(&pfF, 0, sizeof(pfF));
  pfF.count = 1;
  pfF.view = 1;
  pfF.day = 0;
  pfF.time = 0.0f;
  pfF.elapsedMs = 0;
  pfF.intro = 99.0f;       // settings.intro = false
  pfF.burn = 1.0f;
  pfF.speed = PF_S_SPEED;
  pfF.spread = PF_S_SPREAD;
  for (int i = 0; i < 3; i++) {
    PfJet &j = pfF.jets[i];
    j.pos[0] = pfSpawn[0];
    j.pos[1] = pfSpawn[1];
    j.pos[2] = PF_S_ALTITUDE;
    j.yaw = 0.9f;
    j.stunt = -1.0f;
    j.stuntDir = 1.0f;
    j.lastTrail[0] = j.pos[0];
    j.lastTrail[1] = j.pos[1];
  }
  pfF.chase[0] = pfF.chase[1] = pfF.chase[2] = 0.0f;
  pfF.cockpit[0] = pfF.cockpit[1] = pfF.cockpit[2] = 0.0f;
  pfF.follow[0] = pfF.jets[0].pos[0];
  pfF.follow[1] = pfF.jets[0].pos[1];
  pfF.follow[2] = pfF.jets[0].pos[2];
  pfF.cameraYaw = -0.9f * PF_S_CAMERA_FOLLOW;
  pfF.chaseYaw = -0.9f;
  pfF.yawDiff = -0.9f + 0.9f * PF_S_CAMERA_FOLLOW;
  pfF.altitudeGoal = PF_S_ALTITUDE;
  pfF.autoStunt = 7.0f;
  pfF.hintTime = 0.0f;
  for (int i = 0; i < PF_SMOKE_CAPACITY; i++) pfF.smoke[i].life = 0.0f;
  pfF.lockTarget = -1;
  pfLoadBestKills();
  pfResetCombat();
  pfSpawnInitialFoes();
  pfF.bannerT = 0.0f;
  pfF.banner[0] = 0;
  pfF.hp = PF_PLAYER_MAX_HP;
  pfF.missiles = PF_MSL_START;
}

// ---------------------------------------------------------------------------
// QMI8658 IMU 飞行姿态（右倾→右转，后仰 az>0→拉升/爬升，前倾 az<0→俯冲）
// 与 Pinball 相同的重力角定义：竖直握持 (0,+9.8,0) 时 atan2(ay,ax)=90°；
// 右倾使 ax 变负 → 方向角增大 → bankDeg 为正 → 右转。
// ---------------------------------------------------------------------------
static int pfImuReadGravity(float *ax, float *ay, float *az) {
  if (gPfImuDbgEn) { *ax = gPfImuDbgAx; *ay = gPfImuDbgAy; *az = gPfImuDbgAz; return 1; }
  if (!hdImuOK) return 0;
  if (!hdAwake) hdResume();
  if (!hdAwake) return 0;
  AccelerometerData a;
  if (!hdImu.readAccel(a)) return 0;
  *ax = a.mps2.x; *ay = a.mps2.y; *az = a.mps2.z;
  return 1;
}

// 用当前姿态标零：竖直握持时 XY 重力≥0.55g（与 Pinball 相同门槛，平放拒绝）
static int pfImuCalibrateNow() {
  if (!gPfFlight) return 0;
  float ax, ay, az;
  if (!pfImuReadGravity(&ax, &ay, &az)) return 0;
  const float gMag = sqrtf(ax * ax + ay * ay + az * az);
  const float uMag = sqrtf(ax * ax + ay * ay);
  if (gMag < 4.0f) return 0;
  if (uMag < 0.55f * gMag) return -1;
  gPfImuZeroAng = atan2f(ay, ax);
  gPfImuZeroPitch = atan2f(az, uMag + 0.0001f);
  gPfImuCalOk = true;
  gPfImuAutoHas = false;
  gPfImuAutoMs = 0;
  gPfImuBankDeg = 0.0f;
  gPfImuPitchDeg = 0.0f;
  pfF.imuTurn = 0.0f;
  pfF.imuPitch = 0.0f;
  snprintf(pfF.banner, sizeof(pfF.banner), "CAL OK");
  pfF.bannerT = 1.2f;
  Serial.printf("[pf] imu cal ok zeroAng=%.1f zeroPitch=%.1f grav=(%.2f,%.2f,%.2f)\n",
                gPfImuZeroAng * (180.0f / PF_PI), gPfImuZeroPitch * (180.0f / PF_PI), ax, ay, az);
  return 1;
}

static void pfImuPoll(uint32_t nowMs) {
  if (!gPfFlight) return;
  if (nowMs - gPfImuLastMs < 15UL) return;
  const uint32_t dtMs = gPfImuLastMs ? (uint32_t)(nowMs - gPfImuLastMs) : 30UL;
  gPfImuLastMs = nowMs;
  if (!gPfImuOn && !gPfImuDbgEn) return;
  float ax, ay, az;
  if (!pfImuReadGravity(&ax, &ay, &az)) return;
  const float gMag = sqrtf(ax * ax + ay * ay + az * az);
  if (gMag < 1.0f) return;
  const float uMag = sqrtf(ax * ax + ay * ay);
  const float ang = atan2f(ay, ax);
  const float pitchRaw = atan2f(az, uMag + 0.0001f);

  if (!gPfImuCalOk) {
    if (gMag > 4.0f && uMag >= 0.85f * gMag) {
      if (!gPfImuAutoHas) {
        gPfImuAutoHas = true; gPfImuAutoAng = ang; gPfImuAutoPitch = pitchRaw; gPfImuAutoMs = 0;
      } else if (fabsf(pfWrapPi(ang - gPfImuAutoAng)) < 0.04f &&
                 fabsf(pitchRaw - gPfImuAutoPitch) < 0.05f) {
        gPfImuAutoMs += dtMs;
        if (gPfImuAutoMs >= 480UL) {
          gPfImuZeroAng = ang;
          gPfImuZeroPitch = pitchRaw;
          gPfImuCalOk = true;
          gPfImuAutoHas = false;
          gPfImuBankDeg = 0.0f;
          gPfImuPitchDeg = 0.0f;
          pfF.imuTurn = 0.0f;
          pfF.imuPitch = 0.0f;
          snprintf(pfF.banner, sizeof(pfF.banner), "CAL OK");
          pfF.bannerT = 1.2f;
          Serial.printf("[pf] imu auto-zero ang=%.1f pitch=%.1f\n",
                        gPfImuZeroAng * (180.0f / PF_PI), gPfImuZeroPitch * (180.0f / PF_PI));
        }
      } else {
        gPfImuAutoAng = ang; gPfImuAutoPitch = pitchRaw; gPfImuAutoMs = 0;
      }
    } else {
      gPfImuAutoHas = false; gPfImuAutoMs = 0;
    }
  }

  float bankDeg = 0.0f, pitchDeg = 0.0f;
  if (gPfImuCalOk) {
    if (uMag >= 0.35f * gMag) bankDeg = pfWrapPi(ang - gPfImuZeroAng) * (180.0f / PF_PI);
    if (uMag >= 0.35f * gMag) pitchDeg = (pitchRaw - gPfImuZeroPitch) * (180.0f / PF_PI);
  }
  gPfImuBankDeg = bankDeg;
  gPfImuPitchDeg = pitchDeg;
  if (!gPfImuOn || !gPfImuCalOk || pfF.gameOver) {
    // 不操控时输入逐渐回中
    const float rel = 1.0f - expf(-(float)dtMs / 70.0f);
    pfF.imuTurn += (0.0f - pfF.imuTurn) * rel;
    pfF.imuPitch += (0.0f - pfF.imuPitch) * rel;
    return;
  }
  const float deadB = 5.0f, fullB = 25.0f, deadP = 6.0f, fullP = 25.0f;
  float turn = 0.0f, climb = 0.0f;
  if (fabsf(bankDeg) > deadB) {
    turn = (bankDeg - (bankDeg > 0.0f ? deadB : -deadB)) / (fullB - deadB);
    turn = pfClamp(turn, -1.0f, 1.0f);
  }
  // 翻转俯仰操控方向（原后仰=爬升与直觉相反 → 现 pitchDeg>0 俯冲，pitchDeg<0 爬升），
  // 横滚转向/标零/死区/满舵角（±25°）保持不变；gPfImuPitchDeg 仍记录物理俯仰角。
  if (fabsf(pitchDeg) > deadP) {
    const float pitchCtl = -pitchDeg;
    climb = (pitchCtl - (pitchCtl > 0.0f ? deadP : -deadP)) / (fullP - deadP);
    climb = pfClamp(climb, -1.0f, 1.0f);
  }
  const float a = 1.0f - expf(-(float)dtMs / 70.0f);
  pfF.imuTurn += (turn - pfF.imuTurn) * a;
  pfF.imuPitch += (climb - pfF.imuPitch) * a;
  if (fabsf(pfF.imuTurn) < 0.01f) pfF.imuTurn = 0.0f;
  if (fabsf(pfF.imuPitch) < 0.01f) pfF.imuPitch = 0.0f;
}

// ---------------------------------------------------------------------------
// Projection
// ---------------------------------------------------------------------------
struct PfProjection {
  float pos[3];
  float yaw;
  float persp, slope, scale;
  float center[2];
  float roll, jetAlpha, cockpit, steerY;
};
struct PfProjPoint { float x, y, m, depth; };

static inline float pfApplyPersp(const PfProjection &p, float v) { return p.persp * v; }
static inline float pfDividePersp(const PfProjection &p, float v) {
  if (fabsf(p.persp) < 1e-9f) return 0.0f;
  return v / p.persp;
}

static PfProjection pfFlightProjection(int width, int height) {
  PfProjection p;
  const PfJet &j = pfF.jets[0];
  float c = pfF.chase[2];
  float k = pfF.cockpit[2];
  float top = 1.0f - c - k;
  float viewportScale = pfClamp(pfMin((float)width / 427.0f, (float)height / 240.0f), 1.0f / 256.0f, 1.0f);
  memset(&p, 0, sizeof(p));
  p.pos[0] = pfF.follow[0]; p.pos[1] = pfF.follow[1]; p.pos[2] = pfF.follow[2];
  p.yaw = pfF.cameraYaw;
  p.persp = 0.0f;
  p.slope = 1.0f;
  p.scale = viewportScale;
  p.center[0] = (float)(width / 2);
  p.center[1] = (float)(height / 2);
  p.roll = 0.0f;
  p.jetAlpha = 1.0f;
  p.cockpit = k;
  p.steerY = (float)(height / 2);
  if (c == 0.0f && k == 0.0f) return p;

  float distance = pfClamp(PF_S_CHASE_DISTANCE, 1.0f, 8.0f) * (float)PF_JET_L * PF_S_JET_SCALE *
                   (1.0f - 0.16f * pfF.boost);
  float zoom = pfMax(pfClamp(PF_S_CHASE_SIZE, 0.05f, 0.6f) * (float)width / ((float)PF_JET_W * PF_S_JET_SCALE), viewportScale);
  float focal = (float)width * 0.6f * (1.0f - 0.1f * pfF.boost);
  p.pos[0] += (j.pos[0] + sinf(j.yaw) * 64.0f * k - pfF.follow[0]) * k;
  p.pos[1] += (j.pos[1] - cosf(j.yaw) * 64.0f * k - pfF.follow[1]) * k;
  p.pos[2] += (j.pos[2] + 3.0f * PF_S_JET_SCALE - pfF.follow[2]) * k;
  p.persp = c / distance + k / 64.0f;
  p.scale = expf(top * logf(viewportScale) + c * logf(zoom) + k * logf(focal / 64.0f));
  float lean = tanf((45.0f * top + pfClamp(PF_S_CHASE_ANGLE, 2.0f, 40.0f) * c) * PF_PI / 180.0f) -
               0.5f * pfF.climbTilt * c;
  p.slope = pfMax(pfMax(lean + pfApplyPersp(p, pfF.cameraFix) * (1.0f - k),
                        pfApplyPersp(p, pfF.cameraFloor - p.pos[2]) * (1.0f - k)),
                  pfApplyPersp(p, 2.0f - p.pos[2]));
  float pivot = roundf((float)height * 0.34f);
  float chaseY = (float)(height / 2) + (float)height * (0.14f - 0.03f * pfF.boost);
  float cockpitY = pivot + pfDividePersp(p, p.scale) *
                              tanf(pfClamp(j.pitch * 0.8f, -0.6f, 0.6f));
  p.center[1] = top * (float)(height / 2) + c * chaseY + k * cockpitY;
  p.steerY = top * (float)(height / 2) + c * chaseY + k * (float)height * 0.34f;
  p.roll = j.roll * k + pfStuntSpin(j) * pfF.spinCamera;
  float behind = pfF.cameraYaw + pfF.yawDiff;
  p.yaw = pfF.cameraYaw + pfF.yawDiff * (c + k) + pfWrapAngle(-j.yaw - behind) * k;
  p.jetAlpha = 1.0f - pfSmooth((k - 0.12f) / 0.4f);
  return p;
}

static bool pfProjectWithYaw(const PfProjection &p, const float point[3], float sn, float cs, PfProjPoint *out) {
  float dx = point[0] - p.pos[0];
  float dy = point[1] - p.pos[1];
  float depth = -(dx * sn + dy * cs);
  float den = 1.0f + p.persp * depth;
  if (den < 0.12f) return false;
  float m = p.scale * pfRecip(den);
  out->x = p.center[0] + m * (dx * cs - dy * sn);
  out->y = p.center[1] - m * ((point[2] - p.pos[2]) + p.slope * depth);
  out->m = m;
  out->depth = depth;
  return true;
}

// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Pixel Flight audio: 48 kHz stereo I2S, mono mix over the shared audio task.
// Compact 8-bit PCM clips plus synthesized square-wave tones.
// ---------------------------------------------------------------------------
#define PF_AUD_SR 48000
#define PF_AUD_CHUNK 192          // 4 ms @48k，低延迟且 I2S 写入开销小
#define PF_AUD_ONESHOT 4
#define PF_AUD_EV_MAX 16
#define PF_AUD_V_GUN 0
#define PF_AUD_V_ENG 1
#define PF_AUD_V_ONE 2
enum {
  PF_AUD_EV_NONE = 0,
  PF_AUD_EV_EXPLOSION = 1,
  PF_AUD_EV_MISSILE = 2,
  PF_AUD_EV_HIT = 3,
  PF_AUD_EV_ROLL = 4,
  PF_AUD_EV_LEVELUP = 5,
  PF_AUD_EV_GAMEOVER = 6,
  PF_AUD_EV_PICKUP = 7,     // 拾取补给（高音三连）
  PF_AUD_EV_VIEW = 8,       // 切换视角短提示音
  PF_AUD_EV_EMSL = 9,       // 敌机导弹发射（导弹音效轻量播放）
  PF_AUD_EV_EVADE = 10,     // 闪避敌机导弹成功（上行双音）
};
static_assert(PF_AUD_CLIP_COUNT == 6, "PixelFlightAudioAssets clip table must have 6 clips");
struct PfAudVoice { uint8_t active, clip; float pos, step, gain; };

// --- game-side state (written from game loop; read by beep task) ---
static volatile bool sPfAudWanted = false;
static volatile bool sPfAudRunning = false;
static volatile uint8_t sPfAudGunOn = 0;
static volatile uint8_t sPfAudLockState = 0;   // 0=off 1=linking 2=locked
static volatile float sPfAudLockProg = 0.0f;
static volatile float sPfAudSpeed = 1.0f;
static volatile float sPfAudEngineTgt = 0.0f;
static volatile uint8_t sPfAudEvHead = 0, sPfAudEvTail = 0;
static uint8_t sPfAudEvQ[PF_AUD_EV_MAX];
static volatile uint32_t sPfAudEvCount = 0, sPfAudBlocks = 0, sPfAudPeak = 0, sPfAudErr = 0;
static volatile uint32_t sPfAudClipPlays[PF_AUD_CLIP_COUNT] = {0};
// --- audio-task state ---
static PfAudVoice sPfAudV[PF_AUD_V_ONE + PF_AUD_ONESHOT];
static uint8_t sPfAudOneNext = 0;
static float sPfAudDbgGun = 0.0f, sPfAudDbgEng = 0.0f;
static float sPfAudTonePhase = 0.0f, sPfAudToneLP = 0.0f, sPfAudToneEnv = 0.0f;
static uint32_t sPfAudToneSample = 0, sPfAudToneCyc = 0;
static int sPfAudChimeKind = -1, sPfAudChimeIdx = 0;
static uint32_t sPfAudChimeSamples = 0;
static float sPfAudChimePhase = 0.0f;
static const uint16_t sPfAudChimeFreq[5][3] = {{660, 880, 1320}, {392, 294, 196}, {1320, 1760, 2640}, {988, 0, 0}, {1568, 2093, 0}};
static const uint8_t sPfAudChimeCount[5] = {3, 3, 3, 1, 2};
static volatile uint8_t sPfAudWarnState = 0;   // 0=off 1=敌机锁定中 2=导弹来袭
static volatile float sPfAudWarnProx = 0.0f;   // 接近度 0..1
static float sPfAudWarnT = 0.0f, sPfAudWarnPhase = 0.0f;

static inline void pfAudioPushEv(uint8_t ev) {
  if (!sPfAudWanted || ev == PF_AUD_EV_NONE) return;
  portENTER_CRITICAL(&mux);
  const uint8_t next = (uint8_t)((sPfAudEvHead + 1U) % PF_AUD_EV_MAX);
  if (next != sPfAudEvTail) {
    sPfAudEvQ[sPfAudEvHead] = ev;
    sPfAudEvHead = next;
  }
  portEXIT_CRITICAL(&mux);
}
static inline float pfAudClipSample(uint8_t clip, float pos, bool loop) {
  const PfAudioClip &c = PF_AUD_CLIPS[clip];
  uint32_t i = (uint32_t)pos;
  if (i >= c.len) i = c.len - 1;
  const float f = pos - (float)i;
  const int a = (int)c.pcm[i] - 128;
  int b = a;
  if (i + 1U < c.len) b = (int)c.pcm[i + 1U] - 128;
  else if (loop) b = (int)c.pcm[0] - 128;
  return ((float)a + ((float)b - (float)a) * f) * (1.0f / 127.0f);
}
static void pfAudStartOneShot(uint8_t clip, float gain) {
  int slot = -1;
  for (int i = 0; i < PF_AUD_ONESHOT; i++) {
    if (!sPfAudV[PF_AUD_V_ONE + i].active) { slot = i; break; }
  }
  if (slot < 0) {
    slot = (int)(sPfAudOneNext % PF_AUD_ONESHOT);
    sPfAudOneNext = (uint8_t)((sPfAudOneNext + 1U) % PF_AUD_ONESHOT);
  }
  PfAudVoice &v = sPfAudV[PF_AUD_V_ONE + slot];
  v.active = 1; v.clip = clip; v.pos = 0.0f;
  v.step = (float)PF_AUD_CLIPS[clip].rate / (float)PF_AUD_SR;
  v.gain = gain;
  sPfAudClipPlays[clip]++;
}
static void pfAudHandleEvent(uint8_t ev) {
  if (ev == PF_AUD_EV_LEVELUP) {
    sPfAudChimeKind = 0; sPfAudChimeIdx = 0; sPfAudChimeSamples = 0; sPfAudChimePhase = 0.0f;
    return;
  }
  if (ev == PF_AUD_EV_GAMEOVER) {
    sPfAudChimeKind = 1; sPfAudChimeIdx = 0; sPfAudChimeSamples = 0; sPfAudChimePhase = 0.0f;
    return;
  }
  if (ev == PF_AUD_EV_PICKUP) {
    sPfAudChimeKind = 2; sPfAudChimeIdx = 0; sPfAudChimeSamples = 0; sPfAudChimePhase = 0.0f;
    return;
  }
  if (ev == PF_AUD_EV_VIEW) {
    sPfAudChimeKind = 3; sPfAudChimeIdx = 0; sPfAudChimeSamples = 0; sPfAudChimePhase = 0.0f;
    return;
  }
  if (ev == PF_AUD_EV_EVADE) {
    sPfAudChimeKind = 4; sPfAudChimeIdx = 0; sPfAudChimeSamples = 0; sPfAudChimePhase = 0.0f;
    return;
  }
  if (ev == PF_AUD_EV_EMSL) { pfAudStartOneShot(PF_AUD_CLIP_MISSILE, 0.50f); return; }
  if (ev == PF_AUD_EV_EXPLOSION) pfAudStartOneShot(PF_AUD_CLIP_EXPLOSION, 0.86f);
  else if (ev == PF_AUD_EV_MISSILE) pfAudStartOneShot(PF_AUD_CLIP_MISSILE, 0.52f);
  else if (ev == PF_AUD_EV_HIT) pfAudStartOneShot(PF_AUD_CLIP_HIT, 0.80f);
  else if (ev == PF_AUD_EV_ROLL) pfAudStartOneShot(PF_AUD_CLIP_ROLL, 0.48f);
}
static void pfAudDrainEvents() {
  for (;;) {
    uint8_t ev = PF_AUD_EV_NONE;
    portENTER_CRITICAL(&mux);
    if (sPfAudEvHead != sPfAudEvTail) {
      ev = sPfAudEvQ[sPfAudEvTail];
      sPfAudEvTail = (uint8_t)((sPfAudEvTail + 1U) % PF_AUD_EV_MAX);
    }
    portEXIT_CRITICAL(&mux);
    if (ev == PF_AUD_EV_NONE) break;
    sPfAudEvCount++;
    pfAudHandleEvent(ev);
  }
}
static void pfAudResetVoices() {
  memset(sPfAudV, 0, sizeof(sPfAudV));
  for (int i = 0; i < 2; i++) {
    sPfAudV[i].active = 1; sPfAudV[i].clip = (uint8_t)i; sPfAudV[i].pos = 0.0f; sPfAudV[i].gain = 0.0f;
    sPfAudV[i].step = (float)PF_AUD_CLIPS[i].rate / (float)PF_AUD_SR;
  }
  sPfAudOneNext = 0;
  sPfAudDbgGun = 0.0f; sPfAudDbgEng = 0.0f;
  sPfAudTonePhase = 0.0f; sPfAudToneLP = 0.0f; sPfAudToneEnv = 0.0f;
  sPfAudToneSample = 0; sPfAudToneCyc = 0;
  sPfAudChimeKind = -1; sPfAudChimeIdx = 0; sPfAudChimeSamples = 0; sPfAudChimePhase = 0.0f;
}
static void pfAudRender(int16_t *out, int frames, float master) {
  pfAudDrainEvents();
  const float gunTgt = sPfAudGunOn ? 0.42f : 0.0f;
  const float engTgt = sPfAudEngineTgt;
  const float spd = pfClamp(sPfAudSpeed, 0.0f, 1.4f);
  const float engStep = (float)PF_AUD_CLIPS[PF_AUD_CLIP_ENGINE].rate / (float)PF_AUD_SR * (0.94f + 0.10f * spd);
  const float engCoef = 0.0005f;       // ~40 ms
  const float gunCoef = 0.0020f;       // ~10 ms attack/release
  const float gunLen = (float)PF_AUD_CLIPS[PF_AUD_CLIP_GUN].len - 1.0f;
  const float engLen = (float)PF_AUD_CLIPS[PF_AUD_CLIP_ENGINE].len - 1.0f;
  for (int n = 0; n < frames; n++) {
    float mix = 0.0f;
    // gun loop (voice 0)
    {
      PfAudVoice &v = sPfAudV[PF_AUD_V_GUN];
      v.gain += (gunTgt - v.gain) * gunCoef;
      if (v.gain > 0.0004f) {
        mix += pfAudClipSample(v.clip, v.pos, true) * v.gain;
        v.pos += v.step;
        if (v.pos >= gunLen) v.pos -= gunLen;
      }
    }
    // engine loop (voice 1)
    {
      PfAudVoice &v = sPfAudV[PF_AUD_V_ENG];
      v.gain += (engTgt - v.gain) * engCoef;
      if (v.gain > 0.0004f) {
        mix += pfAudClipSample(v.clip, v.pos, true) * v.gain;
        v.pos += engStep;
        if (v.pos >= engLen) v.pos -= engLen;
      }
    }
    // one-shots (voices 2..)
    for (int i = 0; i < PF_AUD_ONESHOT; i++) {
      PfAudVoice &v = sPfAudV[PF_AUD_V_ONE + i];
      if (!v.active) continue;
      mix += pfAudClipSample(v.clip, v.pos, false) * v.gain;
      v.pos += v.step;
      if (v.pos >= (float)(PF_AUD_CLIPS[v.clip].len - 1U)) v.active = 0;
    }
    {
      const uint8_t lk = sPfAudLockState;
      if (lk && master > 0.0f) {
        const float prog = pfClamp(sPfAudLockProg, 0.0f, 1.0f);
        const uint32_t cycLen = (lk >= 2) ? (uint32_t)(PF_AUD_SR / 11) : (uint32_t)(PF_AUD_SR / (4.0f + 6.0f * prog));
        if (++sPfAudToneSample >= (cycLen < 200U ? 200U : cycLen)) { sPfAudToneSample = 0; sPfAudToneCyc++; }
        const bool on = (lk >= 2) ? ((sPfAudToneCyc % 3U) != 2U) : ((sPfAudToneCyc & 1U) == 0U);
        sPfAudToneEnv += ((on ? 1.0f : 0.0f) - sPfAudToneEnv) * 0.004f;
        sPfAudTonePhase += ((lk >= 2) ? 1480.0f : 990.0f) / (float)PF_AUD_SR;
        if (sPfAudTonePhase >= 1.0f) sPfAudTonePhase -= 1.0f;
        const float sq = (sPfAudTonePhase < 0.5f) ? 0.5f : -0.5f;
        sPfAudToneLP += (sq - sPfAudToneLP) * 0.35f;
        mix += sPfAudToneLP * sPfAudToneEnv * 0.11f;
      } else {
        sPfAudToneEnv = 0.0f;
        sPfAudToneSample = 0; sPfAudToneCyc = 0;
      }
    }
    // chime (level-up / game-over / pickup / view): square notes
    if (sPfAudChimeKind >= 0) {
      const float noteDur = (sPfAudChimeKind == 2) ? 0.060f : ((sPfAudChimeKind == 3) ? 0.045f : 0.085f);
      const uint32_t noteLen = (uint32_t)((float)PF_AUD_SR * noteDur);
      if (sPfAudChimeSamples >= noteLen) {
        sPfAudChimeSamples = 0; sPfAudChimePhase = 0.0f; sPfAudChimeIdx++;
        if (sPfAudChimeIdx >= (int)sPfAudChimeCount[sPfAudChimeKind]) { sPfAudChimeKind = -1; }
      }
      if (sPfAudChimeKind >= 0) {
        const uint16_t f = sPfAudChimeFreq[sPfAudChimeKind][sPfAudChimeIdx];
        sPfAudChimePhase += (float)f / (float)PF_AUD_SR;
        if (sPfAudChimePhase >= 1.0f) sPfAudChimePhase -= 1.0f;
        const float sq = (sPfAudChimePhase < 0.5f) ? 1.0f : -1.0f;
        const float env = 1.0f - (float)sPfAudChimeSamples / (float)noteLen;
        mix += sq * env * ((sPfAudChimeKind == 3) ? 0.050f : 0.070f);
        sPfAudChimeSamples++;
      }
    }
    // 敌机导弹锁定/来袭警告音（方波 beep；来袭时越近越急促、音调越高）
    {
      const uint8_t ws = sPfAudWarnState;
      if (ws && master > 0.0f) {
        const float prox = pfClamp(sPfAudWarnProx, 0.0f, 1.0f);
        const float period = (ws == 1) ? 0.36f : (0.42f - 0.30f * prox);
        const float onDur = (ws == 1) ? 0.095f : 0.070f;
        const float freq = (ws == 1) ? 1040.0f : (1500.0f + 520.0f * prox);
        sPfAudWarnT += 1.0f / (float)PF_AUD_SR;
        if (sPfAudWarnT >= period) sPfAudWarnT -= period;
        if (sPfAudWarnT < onDur) {
          sPfAudWarnPhase += freq / (float)PF_AUD_SR;
          if (sPfAudWarnPhase >= 1.0f) sPfAudWarnPhase -= 1.0f;
          const float sq = (sPfAudWarnPhase < 0.5f) ? 1.0f : -1.0f;
          const float lvl = (ws == 2) ? (0.070f + 0.035f * prox) : 0.060f;
          mix += sq * lvl;
        }
      } else {
        sPfAudWarnT = 0.0f; sPfAudWarnPhase = 0.0f;
      }
    }
    float v = mix * master * 30000.0f;
    if (v > 20000.0f) v = 20000.0f + (v - 20000.0f) * 0.33f;
    else if (v < -20000.0f) v = -20000.0f + (v + 20000.0f) * 0.33f;
    if (v > 30000.0f) v = 30000.0f; else if (v < -30000.0f) v = -30000.0f;
    if (speakerMuted) v = 0.0f;
    const int iv = (int)v;
    const uint32_t av = (uint32_t)(iv < 0 ? -iv : iv);
    if (av > sPfAudPeak) sPfAudPeak = av;
    out[2 * n] = (int16_t)iv;
    out[2 * n + 1] = (int16_t)iv;
  }
  sPfAudDbgGun = sPfAudV[PF_AUD_V_GUN].gain;
  sPfAudDbgEng = sPfAudV[PF_AUD_V_ENG].gain;
}
static void pfAudioServiceRun() {
  sPfAudRunning = true;
  i2s_chan_handle_t tx = nullptr;
  bool ready = false;
  while (sPfAudWanted) {
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    if (i2s_new_channel(&cc, &tx, nullptr) != ESP_OK) { tx = nullptr; delay(25); continue; }
    i2s_std_config_t sc = {};
    sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(PF_AUD_SR);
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
    Serial.printf("[pf] audio start 48k stereo clips=%d pcm=%uB (heap int=%u psram=%u)\n", PF_AUD_CLIP_COUNT,
                  (unsigned)(sizeof(PF_AUD_PCM_GUN) + sizeof(PF_AUD_PCM_ENGINE) + sizeof(PF_AUD_PCM_EXPL) +
                             sizeof(PF_AUD_PCM_MSL) + sizeof(PF_AUD_PCM_HIT) + sizeof(PF_AUD_PCM_ROLL)),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    static int16_t out[PF_AUD_CHUNK * 2];
    uint32_t blocks = 0;
    sPfAudBlocks = 0;
    for (int bi = 0; bi < 2 && sPfAudWanted; bi++) {
      pfAudRender(out, PF_AUD_CHUNK, (float)(bi + 1) * 0.5f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sPfAudErr++;
      blocks++;
      sPfAudBlocks = blocks;
    }
    while (sPfAudWanted) {
      pfAudRender(out, PF_AUD_CHUNK, 1.0f);
      size_t done = 0;
      if (i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100)) != ESP_OK) sPfAudErr++;
      blocks++;
      sPfAudBlocks = blocks;
    }
    for (int bi = 0; bi < 3; bi++) {
      pfAudRender(out, PF_AUD_CHUNK, 1.0f - (float)(bi + 1) / 3.0f);
      size_t done = 0;
      i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
      blocks++;
      sPfAudBlocks = blocks;
    }
    memset(out, 0, sizeof(out));
    size_t done = 0;
    i2s_channel_write(tx, out, sizeof(out), &done, pdMS_TO_TICKS(100));
    delay(15);
    sPfAudBlocks = blocks;
    Serial.printf("[pf] audio stop blocks=%u peak=%u err=%u ev=%u plays=%u,%u,%u,%u\n",
                  (unsigned)sPfAudBlocks, (unsigned)sPfAudPeak, (unsigned)sPfAudErr, (unsigned)sPfAudEvCount,
                  (unsigned)sPfAudClipPlays[PF_AUD_CLIP_EXPLOSION], (unsigned)sPfAudClipPlays[PF_AUD_CLIP_MISSILE],
                  (unsigned)sPfAudClipPlays[PF_AUD_CLIP_HIT], (unsigned)sPfAudClipPlays[PF_AUD_CLIP_ROLL]);
    gpio_set_level((gpio_num_t)PA, 0);
  }
  if (tx) {
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
    tx = nullptr;
  }
  sPfAudRunning = false;
}
static bool pfAudioWanted() { return sPfAudWanted; }
static void pfAudioEngineStart() {
  uint32_t waitMs = 0;
  while (sPfAudRunning && waitMs < 100) { delay(1); waitMs++; }
  portENTER_CRITICAL(&mux);
  sPfAudEvHead = 0; sPfAudEvTail = 0;
  portEXIT_CRITICAL(&mux);
  sPfAudBlocks = 0; sPfAudPeak = 0; sPfAudErr = 0; sPfAudEvCount = 0;
  for (int i = 0; i < PF_AUD_CLIP_COUNT; i++) sPfAudClipPlays[i] = 0;
  sPfAudGunOn = 0; sPfAudLockState = 0; sPfAudLockProg = 0.0f;
  sPfAudSpeed = 1.0f; sPfAudEngineTgt = 0.0f;
  sPfAudWarnState = 0; sPfAudWarnProx = 0.0f; sPfAudWarnT = 0.0f; sPfAudWarnPhase = 0.0f;
  pfAudResetVoices();
  sPfAudWanted = true;
  beepKickBasAudio();   // 唤醒常驻 beep 任务切到游戏 48k 音频（与 BAS/Pinball 同一哨兵）
}
static void pfAudioEngineStop() { sPfAudWanted = false; }
static void pfAudioUpdate() {
  if (!gPfFlight) return;
  const bool alive = !pfF.gameOver;
  sPfAudGunOn = (gPfGunHeld && gPfImuOn && alive) ? 1 : 0;
  sPfAudSpeed = pfClamp(pfF.speed / PF_S_SPEED, 0.0f, 1.4f);
  sPfAudEngineTgt = alive ? ((0.18f + 0.10f * pfF.boost) * (pfF.cockpit[2] > 0.5f ? 1.15f : 1.0f)) : 0.0f;
  if (alive && pfF.lockTarget >= 0 && pfF.foes[pfF.lockTarget].alive) {
    sPfAudLockState = (pfF.lockProg >= 1.0f) ? 2 : 1;
    sPfAudLockProg = pfF.lockProg;
  } else {
    sPfAudLockState = 0;
    sPfAudLockProg = 0.0f;
  }
  // 敌机导弹锁定/来袭警告（优先级：来袭导弹 > 敌机锁定）
  if (alive && pfF.emCount > 0) {
    sPfAudWarnState = 2;
    sPfAudWarnProx = pfClamp(1.0f - (pfF.emDist - 10.0f) / 110.0f, 0.0f, 1.0f);
  } else if (alive && pfF.emLock > 0.06f) {
    sPfAudWarnState = 1;
    sPfAudWarnProx = pfClamp(pfF.emLock, 0.0f, 1.0f);
  } else {
    sPfAudWarnState = 0;
    sPfAudWarnProx = 0.0f;
  }
}

// ---------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------
static bool pfUpdateThrust(float dt) {
  pfF.intro += dt;
  pfF.ctl.pointerIdle += dt;
  if (pfF.ctl.holding) pfF.ctl.holdTime += dt;
  bool ready = pfF.intro > 1.9f;
  pfFollowStep(&pfF.burn, ready ? 1.0f : 0.0f, 5.0f, dt);
  bool pushing = ready && ((pfF.ctl.holding && pfF.ctl.holdTime >= 0.2f) || gPfBoostHeld);
  pfFollowStep(&pfF.boost, pushing ? 1.0f : 0.0f, pushing ? 5.0f : 2.4f, dt);
  if (!pushing && pfF.boost < 0.0005f) pfF.boost = 0.0f;
  pfF.speed = PF_S_SPEED * (1.0f + (pfClamp(PF_S_BOOST, 1.0f, 4.0f) - 1.0f) * pfF.boost);
  pfFollowStep(&pfF.spread, PF_S_SPREAD, 11.0f, dt);
  return ready;
}

static void pfUpdateTerrainFloor(float clearance, float dt) {
  const PfJet &j = pfF.jets[0];
  float sn = sinf(j.yaw), cs = cosf(j.yaw);
  float ground = -PF_BIG;
  for (int i = 0; i <= 4; i++) {
    float distance = pfF.speed * 0.16f * (float)i;
    for (int side = -1; side <= 1; side++) {
      float px = j.pos[0] + sn * distance + cs * (float)side * 7.0f;
      float py = j.pos[1] - cs * distance + sn * (float)side * 7.0f;
      ground = pfMax(ground, (float)pfWorldHeight(pfFloorI(px), pfFloorI(py)));
    }
  }
  float floorTarget = ground + clearance;
  if (pfF.floorH == 0.0f) pfF.floorH = floorTarget;
  float rate = floorTarget > pfF.floorH ? 9.0f : 3.0f;
  pfFollowStep(&pfF.floorH, floorTarget, rate, dt);
}

static float pfAutoPilotTurn(float rate, float dt) {
  float t = pfF.time;
  float turn = rate * (0.62f * sinf(t * 0.31f + 1.3f) + 0.38f * sinf(t * 0.73f + 0.4f) + 0.22f * sinf(t * 0.17f));
  pfF.autoStunt -= dt;
  if (pfF.autoStunt <= 0.0f) {
    pfRoll();
    uint32_t seed = (uint32_t)pfFloorI(t * 10.0f);
    pfF.autoStunt = 9.0f + ((float)pfHash8(seed) / 255.0f) * 7.0f;
  }
  return pfClamp(turn, -rate, rate);
}

static void pfSteering(bool ready, const PfProjection &oldCam, int width, int height,
                       float clearance, float ceiling, float climbRate, float rate, float dt,
                       float *outTurn, bool *outFlown) {
  *outTurn = 0.0f; *outFlown = false;
  if (!ready) return;
  if (pfF.gameOver) { *outTurn = 0.0f; *outFlown = true; return; }
  if (gPfImuOn && gPfImuCalOk) {
    // IMU 侧倾转向（imuTurn -1..1 × agility），自动驾驶关闭
    *outTurn = pfClamp(pfF.imuTurn, -1.0f, 1.0f) * rate;
    *outFlown = true;
    return;
  }
  bool hasPtr = pfF.ctl.hasPointer && pfF.ctl.pointerIdle < 5.0f;
  if (!hasPtr) {
    *outTurn = pfAutoPilotTurn(rate, dt);
    *outFlown = false;
    return;
  }
  float px = pfF.ctl.pointer[0], py = pfF.ctl.pointer[1];
  bool following = (pfF.chase[2] + pfF.cockpit[2]) > 0.5f;
  if (following) {
    float turn = pfClamp((px - oldCam.center[0]) / ((float)width * 0.26f), -1.0f, 1.0f);
    float centerY = oldCam.steerY;
    float raw = (py < centerY) ? (centerY - py) / pfMax(centerY, 1.0f)
                               : -(py - centerY) / pfMax((float)height - centerY, 1.0f);
    float up = pfSign(raw) * pfMax(fabsf(raw) - 0.08f, 0.0f) / 0.92f;
    float cruise = PF_S_ALTITUDE;
    pfF.altitudeGoal = up >= 0.0f ? cruise + up * (ceiling - cruise) : cruise + up * (cruise - pfF.floorH);
    turn = fabsf(turn) > 0.06f ? turn * rate : 0.0f;
    *outTurn = turn; *outFlown = true;
    return;
  }
  // Overhead: steer toward the pointer in screen space.
  const PfJet &player = pfF.jets[0];
  float sn = sinf(oldCam.yaw), cs = cosf(oldCam.yaw);
  PfProjPoint pt;
  if (!pfProjectWithYaw(oldCam, player.pos, sn, cs, &pt)) { *outFlown = false; return; }
  float dx = px - pt.x, dy = py - pt.y;
  if (dx * dx + dy * dy <= 324.0f) { *outTurn = 0.0f; *outFlown = true; return; }
  float heading = atan2f(dx * cs + dy * sn, dx * sn - dy * cs);
  *outTurn = pfClamp(pfWrapAngle(heading - player.yaw) * 2.6f, -rate, rate);
  *outFlown = true;
}

static void pfMovePlayer(float dt, float want, bool flown, float clearance, float ceiling,
                         float climbRate, float rate, float *outSin, float *outCos) {
  PfJet &j = pfF.jets[0];
  // 上翻 360° 机动期间由圆环轨迹接管位置/姿态（结束回到原高度与原航向）
  if (pfF.loopActive) {
    pfF.loopT += dt;
    const float lt = pfF.loopT / pfF.loopDur;
    if (lt >= 1.0f) {
      pfF.loopActive = 0; pfF.loopT = 0.0f;
      j.pos[0] = pfF.loopStart[0]; j.pos[1] = pfF.loopStart[1]; j.pos[2] = pfF.loopStart[2];
      j.pitch = 0.0f; j.roll *= 0.5f; j.yawRate = 0.0f;
      pfF.altitudeGoal = pfF.loopStart[2];
      pfF.climbVel = 0.0f; pfF.climbTilt = 0.0f;
      pfF.dodgeInvT = pfMax(pfF.dodgeInvT, 0.15f);
    } else {
      const float th = lt * PF_TAU;
      const float R = pfF.loopR;
      j.pos[0] = pfF.loopStart[0] + pfF.loopFx * R * sinf(th);
      j.pos[1] = pfF.loopStart[1] + pfF.loopFy * R * sinf(th);
      j.pos[2] = pfF.loopStart[2] + R * (1.0f - cosf(th));
      j.yawRate = 0.0f;
      j.roll = 0.0f;
      j.pitch = th;
      const float cth = cosf(th);
      j.vel[0] = pfF.loopFx * pfF.speed * cth;
      j.vel[1] = pfF.loopFy * pfF.speed * cth;
      pfF.climbVel = pfF.speed * sinf(th);
      pfF.climbTilt = 0.0f;
      pfF.head[0] *= 0.985f; pfF.head[1] *= 0.985f;
      *outSin = pfF.loopFx; *outCos = -pfF.loopFy;
      return;
    }
  }
  pfFollowStep(&j.yawRate, want, 2.6f, dt);
  j.yaw += j.yawRate * dt;
  float turn = j.yawRate / rate;
  float bank = pfClamp(turn, -1.0f, 1.0f);
  pfFollowStep(&j.roll, bank * PF_S_BANK * PF_PI / 180.0f, 5.0f, dt);
  float sn = sinf(j.yaw), cs = cosf(j.yaw);
  j.vel[0] = sn * pfF.speed;
  j.vel[1] = -cs * pfF.speed;
  j.pos[0] += j.vel[0] * dt;
  j.pos[1] += j.vel[1] * dt;
  if (!flown) pfFollowStep(&pfF.altitudeGoal, PF_S_ALTITUDE, 0.9f, dt);
  pfF.altitudeGoal = pfClamp(pfF.altitudeGoal, pfF.floorH, ceiling);
  float dz = (pfF.altitudeGoal + sinf(pfF.time * 0.9f) * 1.5f - j.pos[2]) * (1.0f - expf(-dt * 3.0f));
  dz = pfClamp(dz, -climbRate * dt, climbRate * dt);
  j.pos[2] += dz;
  float hard = (float)pfWorldHeight(pfFloorI(j.pos[0]), pfFloorI(j.pos[1])) + clearance * 0.7f;
  if (j.pos[2] < hard) pfFollowStep(&j.pos[2], hard, 22.0f, dt);
  pfFollowStep(&pfF.climbVel, dz / pfMax(dt, 0.0001f), 6.0f, dt);
  pfF.climbTilt = pfClamp(pfSign(pfF.climbVel) * pfMax(fabsf(pfF.climbVel) - 3.0f, 0.0f) /
                              pfMax(pfF.speed, 20.0f) * 1.25f, -0.5f, 0.5f);
  pfFollowStep(&j.pitch, fabsf(turn) * 0.1f + pfF.climbTilt, 4.0f, dt);
  float g0 = bank * 6.4f + sinf(pfF.time * 0.53f) * 0.3f;
  float g1 = pfClamp(pfF.climbTilt / 0.5f, -1.0f, 1.0f) * 3.4f + pfF.boost * 1.6f +
             sinf(pfF.time * 0.71f + 1.0f) * 0.25f;
  float a = 1.0f - expf(-dt * 8.5f);
  pfF.head[0] += (g0 - pfF.head[0]) * a;
  pfF.head[1] += (g1 - pfF.head[1]) * a;
  *outSin = sn; *outCos = cs;
}

static void pfMoveFormation(float sn, float cs, float clearance, float dt) {
  const PfJet &player = pfF.jets[0];
  for (int i = 1; i < pfF.count; i++) {
    PfJet &j = pfF.jets[i];
    float side = (i == 1) ? -1.0f : 1.0f;
    float x = side * ((float)PF_JET_W * 1.2f * PF_S_JET_SCALE + 2.0f);
    float y = (float)PF_JET_L * 0.74f * PF_S_JET_SCALE;
    float target[2];
    target[0] = player.pos[0] + cs * x - sn * y;
    target[1] = player.pos[1] + sn * x + cs * y;
    for (int k = 0; k < 2; k++) {
      float old = j.pos[k];
      j.pos[k] += player.vel[k] * dt;
      pfFollowStep(&j.pos[k], target[k], 3.2f, dt);
      j.vel[k] = (j.pos[k] - old) / dt;
    }
    j.yaw += pfWrapAngle(player.yaw - j.yaw) * (1.0f - expf(-dt * 4.0f));
    pfFollowStep(&j.roll, player.roll, 3.2f, dt);
    j.pitch = player.pitch;
    float altTarget = player.pos[2] + sinf(pfF.time * 1.1f + (float)i * 2.0f) * 1.2f;
    pfFollowStep(&j.pos[2], altTarget, 3.0f, dt);
    float hard = (float)pfWorldHeight(pfFloorI(j.pos[0]), pfFloorI(j.pos[1])) + clearance * 0.7f;
    if (j.pos[2] < hard) j.pos[2] = hard;
  }
}

static void pfRecordTrajectories(float rate, float dt) {
  float turnLoad = fabsf(pfF.jets[0].yawRate) / rate;
  for (int idx = 0; idx < pfF.count; idx++) {
    PfJet &j = pfF.jets[idx];
    float target = turnLoad + (j.stunt >= 0.0f ? 0.7f : 0.0f) + pfF.boost * 0.9f + fabsf(pfF.climbTilt);
    pfFollowStep(&j.load, pfClamp(target, 0.0f, 1.0f), 2.5f, dt);
    if (j.stunt >= 0.0f) {
      if (j.stuntDelay > 0.0f) j.stuntDelay -= dt;
      else {
        j.stunt += dt / 0.85f;
        if (j.stunt >= 1.0f) j.stunt = -1.0f;
      }
    }
    float ddx = j.pos[0] - j.lastTrail[0], ddy = j.pos[1] - j.lastTrail[1];
    if (ddx * ddx + ddy * ddy > 6.25f) {
      j.lastTrail[0] = j.pos[0];
      j.lastTrail[1] = j.pos[1];
      float axes[3][3];
      pfJetAxes(j, axes);
      float local[3];
      local[1] = pfJetPivotY() - 33.0f;
      local[2] = 4.0f - pfJetPivotZ();
      for (int w = 0; w < 2; w++) {
        local[0] = (w == 0) ? -15.5f : 15.5f;
        PfTrailPoint &tp = j.trail[w][j.trailHead];
        for (int c = 0; c < 3; c++)
          tp.p[c] = j.pos[c] + PF_S_JET_SCALE * (local[0] * axes[0][c] + local[1] * axes[1][c] + local[2] * axes[2][c]);
        tp.born = pfF.time;
      }
      j.trailHead = (j.trailHead + 1) % PF_TRAIL_CAPACITY;
      j.trailLen = j.trailLen + 1;
      if (j.trailLen > PF_TRAIL_CAPACITY) j.trailLen = PF_TRAIL_CAPACITY;
    }
  }
}

static float pfFlameLength() {
  return (0.07f + 0.17f * PF_S_AFTERBURNER) * (float)PF_JET_L * pfF.burn *
         pfClamp(1.6f - pfF.spread * 0.6f, 0.0f, 1.0f) * (1.0f + 1.6f * pfF.boost);
}
static float pfFlameBend() {
  return pfClamp(pfF.jets[0].yawRate / pfMax(PF_S_AGILITY, 0.1f), -1.0f, 1.0f) * 0.36f;
}

static void pfEmitSmoke(float dt) {
  pfF.smokeClock += dt;
  if (pfF.smokeClock < (0.034f - 0.012f * pfF.boost) || pfF.burn <= 0.6f || pfF.spread >= 2.0f) return;
  pfF.smokeClock = 0.0f;
  float length = pfFlameLength();
  float bend = pfFlameBend();
  float t = length * 0.78f;
  const float *velocity = pfF.jets[0].vel;
  for (int i = 0; i < pfF.count; i++) {
    PfJet &j = pfF.jets[i];
    int head = pfF.smokeHead;
    float side = ((head + i) & 1) ? 1.0f : -1.0f;
    float nozzle[3];
    pfJetNozzle(side, nozzle);
    float local[3];
    local[0] = nozzle[0] + bend * t * t / pfMax(length, 1.0f);
    local[1] = nozzle[1] - t;
    local[2] = nozzle[2] * pfF.spread;
    PfSmoke &sm = pfF.smoke[head];
    pfJetLocal(j, local, PF_S_JET_SCALE, sm.pos);
    sm.born = pfF.time;
    sm.size = (1.3f + (float)pfHash8((uint32_t)(head * 31 + 7)) / 255.0f * 1.2f) * PF_S_JET_SCALE;
    sm.push[0] = -velocity[0] * 0.3f + ((float)pfHash8((uint32_t)(head * 17 + 3)) - 128.0f) * 0.05f;
    sm.push[1] = -velocity[1] * 0.3f + ((float)pfHash8((uint32_t)(head * 13 + 5)) - 128.0f) * 0.05f;
    sm.strength = (0.46f + 0.36f * pfF.boost) * pfClamp(PF_S_AFTERBURNER * 1.4f, 0.0f, 1.0f);
    sm.life = 0.75f + 0.5f * pfF.boost + (float)pfHash8((uint32_t)(head * 5)) / 255.0f * 0.3f;
    pfF.smokeHead = (head + 1) % PF_SMOKE_CAPACITY;
  }
}

static void pfFollowCamera(const PfProjection &oldCamera, float sn, float cs, float dt) {
  float targets[2] = {pfF.view == 1 ? 1.0f : 0.0f, pfF.view == 2 ? 1.0f : 0.0f};
  float ease = 1.0f - expf(-dt * 7.6f / pfClamp(PF_S_TRANSITION, 0.2f, 8.0f));
  float *weights[2] = {pfF.chase, pfF.cockpit};
  for (int w = 0; w < 2; w++) {
    float goal = targets[w];
    for (int i = 0; i < 3; i++) {
      float prev = (i == 0) ? goal : weights[w][i - 1];
      weights[w][i] += (prev - weights[w][i]) * ease;
    }
  }
  bool settled = true;
  for (int i = 0; i < 3; i++)
    if (fabsf(pfF.chase[i] - targets[0]) > 1.0f / 512.0f || fabsf(pfF.cockpit[i] - targets[1]) > 1.0f / 512.0f)
      settled = false;
  if (settled) {
    for (int i = 0; i < 3; i++) { pfF.chase[i] = targets[0]; pfF.cockpit[i] = targets[1]; }
  }
  const PfJet &player = pfF.jets[0];
  float look = (22.0f + 16.0f * pfF.boost) * (1.0f - pfF.chase[2] - pfF.cockpit[2]);
  float targetPos[2] = {player.pos[0] + sn * look, player.pos[1] - cs * look};
  for (int k = 0; k < 2; k++) {
    pfF.follow[k] += player.vel[k] * dt;
    pfFollowStep(&pfF.follow[k], targetPos[k], 3.5f, dt);
  }
  pfFollowStep(&pfF.cameraYaw, -player.yaw * pfClamp(PF_S_CAMERA_FOLLOW, 0.0f, 1.0f), 1.6f, dt);
  pfFollowStep(&pfF.follow[2], player.pos[2], 3.0f, dt);

  float fix = 0.0f;
  pfF.cameraFloor = 0.0f;
  if (pfF.chase[2] > 0.3f && oldCamera.persp > 1.0f / 10000.0f) {
    float back = 1.0f / oldCamera.persp;
    float osn = sinf(oldCamera.yaw), ocs = cosf(oldCamera.yaw);
    float bx = oldCamera.pos[0] + osn * back;
    float by = oldCamera.pos[1] + ocs * back;
    float high = -PF_BIG;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++)
        high = pfMax(high, (float)pfWorldHeight(pfFloorI(bx + (float)dx * 9.0f), pfFloorI(by + (float)dy * 9.0f)));
    pfF.cameraFloor = high + 5.0f;
    float nominal = pfF.follow[2] + oldCamera.slope * back;
    float wanted = pfMax(nominal, pfF.cameraFloor);
    if (wanted > PF_CLOUD_ALT - 3.0f && wanted < PF_MAX_HEIGHT + 3.0f) {
      wanted = (player.pos[2] < PF_CLOUD_ALT - 8.0f) ? pfMax(pfF.cameraFloor, PF_CLOUD_ALT - 3.0f) : PF_MAX_HEIGHT + 3.0f;
    }
    fix = wanted - nominal;
  }
  pfFollowStep(&pfF.cameraFix, fix, 7.0f, dt);
  pfFollowStep(&pfF.chaseYaw, -player.yaw, 3.4f, dt);
  float raw = pfF.chaseYaw - pfF.cameraYaw;
  if (pfF.chase[2] == 0.0f && pfF.cockpit[2] == 0.0f) pfF.yawDiff = pfWrapAngle(raw);
  else pfF.yawDiff += pfWrapAngle(raw - pfF.yawDiff);
}

static void pfCycleView() {
  pfF.view = (pfF.view + 1) % 3;
  pfF.hintTime = 0.0f;
  pfAudioPushEv(PF_AUD_EV_VIEW);
  Serial.printf("[pf] view -> %d\n", pfF.view);
}

// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
static inline float pfSegDist2(const float a[3], const float b[3], const float p[3]) {
  const float abx = b[0] - a[0], aby = b[1] - a[1], abz = b[2] - a[2];
  const float apx = p[0] - a[0], apy = p[1] - a[1], apz = p[2] - a[2];
  const float d2 = abx * abx + aby * aby + abz * abz;
  float tt = d2 > 1e-6f ? (apx * abx + apy * aby + apz * abz) / d2 : 0.0f;
  tt = pfClamp(tt, 0.0f, 1.0f);
  const float cx = apx - abx * tt, cy = apy - aby * tt, cz = apz - abz * tt;
  return cx * cx + cy * cy + cz * cz;
}

static void pfClearEntities() {
  memset(pfF.foes, 0, sizeof(pfF.foes));
  memset(pfF.pb, 0, sizeof(pfF.pb));
  memset(pfF.eb, 0, sizeof(pfF.eb));
  memset(pfF.ms, 0, sizeof(pfF.ms));
  memset(pfF.emsl, 0, sizeof(pfF.emsl));
  memset(pfF.booms, 0, sizeof(pfF.booms));
  memset(pfF.drops, 0, sizeof(pfF.drops));
  memset(pfF.popups, 0, sizeof(pfF.popups));
  pfF.lockTarget = -1;
  pfF.lockProg = 0.0f;
  pfF.lockFullT = 0.0f;
  pfF.lockFired = 0;
}

static void pfResetCombat() {
  pfClearEntities();
  pfF.level = 1;
  pfF.kills = 0;
  pfF.score = 0;
  pfF.hp = PF_PLAYER_MAX_HP;
  pfF.missiles = PF_MSL_START;
  pfF.best = gPfBestKills;
  pfF.bestScore = gPfBestScore;
  pfF.combo = 0; pfF.maxCombo = 0; pfF.comboT = 0.0f;
  pfF.newBest = 0;
  pfF.shakeT = 0.0f; pfF.shakeDur = 1.0f; pfF.shakeAmp = 0.0f;
  pfF.invulnT = 0.0f;
  pfF.hurtT = 0.0f;
  pfF.dodgeCd = 0.0f;
  pfF.dodgeInvT = 0.0f;
  pfF.gunCd = 0.0f;
  pfF.muzzleT = 0.0f;
  pfF.spawnT = 0.0f;
  pfF.spawnSeq = 0;
  pfF.bannerT = 0.0f;
  pfF.banner[0] = 0;
  pfF.aimFlashT = 0.0f;
  pfF.lockFullT = 0.0f;
  pfF.lockFired = 0;
  pfF.loopActive = 0; pfF.loopT = 0.0f; pfF.loopDur = PF_LOOP_DUR; pfF.loopR = 0.0f; pfF.loopCd = 0.0f;
  pfF.loopStart[0] = pfF.loopStart[1] = pfF.loopStart[2] = 0.0f; pfF.loopFx = 0.0f; pfF.loopFy = -1.0f;
  pfF.emLaunchCd = 0.0f; pfF.emLock = 0.0f; pfF.emDist = 9999.0f; pfF.emBearing = 0.0f;
  pfF.emLockFoe = -1; pfF.emCount = 0; pfF.evaded = 0;
  pfF.gameOver = false;
}

static void pfBoomAdd(const float pos[3], float dur, float size, uint16_t color) {
  for (int i = 0; i < PF_BOOM_MAX; i++) {
    if (pfF.booms[i].alive) continue;
    PfBoom &b = pfF.booms[i];
    b.alive = 1;
    b.pos[0] = pos[0]; b.pos[1] = pos[1]; b.pos[2] = pos[2];
    b.age = 0.0f; b.dur = dur; b.size = size; b.color = color;
    return;
  }
}

static void pfPopupAdd(const float pos[3], const char *text, uint16_t color) {
  int slot = -1;
  float oldest = -1.0f;
  for (int i = 0; i < PF_POPUP_MAX; i++) {
    if (!pfF.popups[i].alive) { slot = i; break; }
    if (pfF.popups[i].age > oldest) { oldest = pfF.popups[i].age; slot = i; }
  }
  if (slot < 0) return;
  PfPopup &p = pfF.popups[slot];
  p.alive = 1; p.age = 0.0f; p.color = color;
  p.pos[0] = pos[0]; p.pos[1] = pos[1]; p.pos[2] = pos[2] + 4.0f;
  snprintf(p.text, sizeof(p.text), "%s", text ? text : "");
}
static void pfDropAdd(const float pos[3], int kind) {
  int slot = -1;
  for (int i = 0; i < PF_DROP_MAX; i++) if (!pfF.drops[i].alive) { slot = i; break; }
  if (slot < 0) return;
  PfDrop &d = pfF.drops[slot];
  d.alive = 1; d.kind = (uint8_t)(kind & 1); d.age = 0.0f;
  d.pos[0] = pos[0]; d.pos[1] = pos[1]; d.pos[2] = pos[2];
  Serial.printf("[pf] drop spawn kind=%d at=(%.0f,%.0f,%.0f)\n", (int)d.kind, pos[0], pos[1], pos[2]);
}
static const char *pfRankName(int score) {
  if (score >= 9000) return "LEGEND";
  if (score >= 4000) return "ACE";
  if (score >= 1500) return "PILOT";
  return "ROOKIE";
}
static void pfBoomBurst(const float pos[3], int n, float size) {
  for (int i = 0; i < n; i++) {
    float p[3] = {pos[0], pos[1], pos[2]};
    if (i > 0) {
      p[0] += ((float)(int)(pfHash8((uint32_t)(i * 31 + 7)) & 31) - 15.5f) * 0.4f;
      p[1] += ((float)(int)(pfHash8((uint32_t)(i * 17 + 3)) & 31) - 15.5f) * 0.4f;
      p[2] += ((float)(int)(pfHash8((uint32_t)(i * 13 + 5)) & 15) - 7.5f) * 0.4f;
    }
    pfBoomAdd(p, 0.35f + 0.08f * (float)i, size * (1.0f - 0.12f * (float)i), (i & 1) ? 0xFFE0 : 0xFB40);
  }
}

static void pfKillFoe(int idx) {
  if (idx < 0 || idx >= PF_FOE_MAX || !pfF.foes[idx].alive) return;
  PfFoe &f = pfF.foes[idx];
  const bool isAce = (f.kind == 1);
  f.alive = 0;
  pfF.kills++;
  // 连击：3.0s 内连续击杀累加，倍率上限 x5；3.0s 无击杀清零
  if (pfF.comboT > 0.0f && pfF.combo > 0) pfF.combo++;
  else pfF.combo = 1;
  pfF.comboT = 3.0f;
  if (pfF.combo > pfF.maxCombo) pfF.maxCombo = pfF.combo;
  int mult = pfF.combo > 5 ? 5 : pfF.combo;
  const int gain = 100 * pfF.level * mult * (isAce ? 2 : 1);
  pfF.score += gain;
  char pop[12];
  snprintf(pop, sizeof(pop), "+%d", gain);
  pfPopupAdd(f.pos, pop, isAce ? pfRgb565(255, 224, 110) : 0xFFFB);
  const int newLevel = 1 + pfF.kills / PF_LEVEL_STEP;
  if (newLevel > pfF.level) {
    pfF.level = newLevel;
    if (pfF.hp < PF_PLAYER_MAX_HP) pfF.hp++;
    if (pfF.missiles < PF_MSL_MAX_AMMO) pfF.missiles++;
    snprintf(pfF.banner, sizeof(pfF.banner), "LEVEL %d", pfF.level);
    pfF.bannerT = 1.6f;
    pfF.invulnT = pfMax(pfF.invulnT, 0.8f);
    pfAudioPushEv(PF_AUD_EV_LEVELUP);
    Serial.printf("[pf] level up=%d jets=%d hp=%d msl=%d cap=%d\n", pfF.level, pfF.kills, pfF.hp, pfF.missiles, pfFoeCap());
  }
  pfBoomBurst(f.pos, isAce ? 8 : 5, isAce ? 12.0f : 9.0f);
  pfAudioPushEv(PF_AUD_EV_EXPLOSION);
  if (pfF.lockTarget == idx) { pfF.lockTarget = -1; pfF.lockProg = 0.0f; pfF.lockFullT = 0.0f; pfF.lockFired = 0; }
  // 补给掉落：王牌必掉；普通机在需要修复/补弹时 22% 概率掉落
  {
    const bool needHp = pfF.hp < PF_PLAYER_MAX_HP;
    const bool needMsl = pfF.missiles < PF_MSL_MAX_AMMO;
    bool drop = isAce;
    if (!drop && (needHp || needMsl)) drop = ((pfHash8((uint32_t)(pfF.kills * 37 + 11)) & 255U) < 56U);
    if (drop) {
      int kind;
      if (needHp && needMsl) kind = (pfHash8((uint32_t)(pfF.kills * 13 + 5)) & 1U) ? 1 : 0;
      else if (needHp) kind = 0;
      else if (needMsl) kind = 1;
      else kind = (pfHash8((uint32_t)(pfF.kills * 7 + 3)) & 1U) ? 1 : 0;
      pfDropAdd(f.pos, kind);
    }
  }
  Serial.printf("[pf] kill foe K=%d score=%d combo=%d mult=%d ace=%d\n", pfF.kills, pfF.score, pfF.combo, mult, (int)isAce);
}

static void pfHitFoe(int idx, float dmg, const float hitPos[3]) {
  if (idx < 0 || idx >= PF_FOE_MAX || !pfF.foes[idx].alive) return;
  PfFoe &f = pfF.foes[idx];
  f.hp -= dmg;
  pfBoomAdd(hitPos, 0.22f, 2.2f, 0xFFE0);
  if (f.hp <= 0.0f) pfKillFoe(idx);
}

static bool pfDamagePlayer() {
  if (!gPfFlight || pfF.gameOver) return false;
  if (pfF.invulnT > 0.0f || pfF.dodgeInvT > 0.0f) return false;
  pfF.hp--;
  pfF.invulnT = PF_HURT_INV;
  pfF.hurtT = 0.45f;
  pfF.shakeDur = 0.26f; pfF.shakeT = 0.26f; pfF.shakeAmp = 2.2f;
  pfBoomBurst(pfF.jets[0].pos, 3, 5.0f);
  pfAudioPushEv(PF_AUD_EV_HIT);
  Serial.printf("[pf] player hit hp=%d invuln=%.1f\n", pfF.hp, pfF.invulnT);
  if (pfF.hp <= 0) {
    pfF.hp = 0;
    pfF.gameOver = true;
    gPfGunHeld = false;
    gPfBoostHeld = false;
    gPfRightGestureUsed = true;
    gPfTouchZone = 0;
    pfF.shakeDur = 0.50f; pfF.shakeT = 0.50f; pfF.shakeAmp = 3.0f;
    pfAudioPushEv(PF_AUD_EV_GAMEOVER);
    if (pfF.kills > gPfBestKills) {
      gPfBestKills = pfF.kills;
      pfF.best = gPfBestKills;
      pfSaveBestKills(gPfBestKills);
    } else {
      pfF.best = gPfBestKills;
    }
    // 最高分持久化 + 新纪录标记
    pfF.newBest = 0;
    if (pfF.score > gPfBestScore) {
      gPfBestScore = pfF.score;
      pfSaveBestScore(gPfBestScore);
      pfF.newBest = 1;
    }
    pfF.bestScore = gPfBestScore;
    Serial.printf("[pf] game over K=%d L=%d best=%d S=%d bestS=%d newBest=%d\n", pfF.kills, pfF.level, pfF.best, pfF.score, pfF.bestScore, (int)pfF.newBest);
  }
  return true;
}

static void pfTryDodge() {
  if (!gPfFlight || pfF.gameOver || pfF.dodgeCd > 0.0f) return;
  if (pfF.jets[0].stunt >= 0.0f || pfF.loopActive) return;
  pfRoll();
  pfF.dodgeInvT = PF_DODGE_INV;
  pfF.dodgeCd = PF_DODGE_CD;
  pfAudioPushEv(PF_AUD_EV_ROLL);
  Serial.println("[pf] dodge");
}
// 右半屏上滑 → 向上 360° 翻转一圈（竖直圆环机动，用于甩开后方追击/绕到敌机后方）
static bool pfTryLoop() {
  if (!gPfFlight || pfF.gameOver) return false;
  if (pfF.loopActive || pfF.loopCd > 0.0f) return false;
  const PfJet &j = pfF.jets[0];
  if (j.stunt >= 0.0f) return false;
  pfF.loopActive = 1;
  pfF.loopT = 0.0f;
  pfF.loopDur = PF_LOOP_DUR;
  pfF.loopStart[0] = j.pos[0]; pfF.loopStart[1] = j.pos[1]; pfF.loopStart[2] = j.pos[2];
  pfF.loopFx = sinf(j.yaw); pfF.loopFy = -cosf(j.yaw);
  pfF.loopR = pfMax(pfF.speed * pfF.loopDur / PF_TAU, 9.0f);
  pfF.loopCd = PF_LOOP_CD;
  pfF.altitudeGoal = j.pos[2];
  pfAudioPushEv(PF_AUD_EV_ROLL);
  Serial.printf("[pf] loop up 360 R=%.1f dur=%.2f\n", pfF.loopR, pfF.loopDur);
  return true;
}

static bool pfTryLaunchMissile() {
  if (!gPfFlight || pfF.gameOver) return false;
  if (pfF.missiles <= 0) { pfF.aimFlashT = 0.35f; Serial.println("[pf] msl empty"); return false; }
  if (pfF.lockTarget < 0 || pfF.lockProg < 1.0f || !pfF.foes[pfF.lockTarget].alive) {
    pfF.aimFlashT = 0.35f;
    Serial.println("[pf] no lock");
    return false;
  }
  int slot = -1;
  for (int i = 0; i < PF_MSL_MAX; i++) if (!pfF.ms[i].alive) { slot = i; break; }
  if (slot < 0) return false;
  const PfJet &pj = pfF.jets[0];
  const PfFoe &foe = pfF.foes[pfF.lockTarget];
  PfMissile &m = pfF.ms[slot];
  m.alive = 1; m.target = pfF.lockTarget; m.age = 0.0f; m.life = 3.2f;
  float local[3] = {-8.0f, 4.0f, -2.0f};
  pfJetLocal(pj, local, PF_S_JET_SCALE, m.pos);
  m.prev[0] = m.pos[0]; m.prev[1] = m.pos[1]; m.prev[2] = m.pos[2];
  float dx = foe.pos[0] - m.pos[0], dy = foe.pos[1] - m.pos[1], dz = foe.pos[2] - m.pos[2];
  float len = sqrtf(dx * dx + dy * dy + dz * dz);
  if (len < 0.01f) { dx = sinf(pj.yaw); dy = -cosf(pj.yaw); dz = 0.0f; len = 1.0f; }
  m.dir[0] = dx / len; m.dir[1] = dy / len; m.dir[2] = dz / len;
  pfF.missiles--;
  pfF.lockProg = 0.0f; pfF.lockFullT = 0.0f; pfF.lockFired = 1;   // 手动发射后需重新锁定 0.5s
  pfAudioPushEv(PF_AUD_EV_MISSILE);
  Serial.printf("[pf] missile fired target=%d left=%d\n", m.target, pfF.missiles);
  return true;
}

static void pfSpawnPlayerBullet() {
  int slot = -1;
  for (int i = 0; i < PF_PB_MAX; i++) if (!pfF.pb[i].alive) { slot = i; break; }
  if (slot < 0) return;
  const PfJet &pj = pfF.jets[0];
  PfBullet &b = pfF.pb[slot];
  // 双翼机炮口（收敛到准星）：横向偏移 ±7 局部单位，弹道向 ±20° 锥内最近敌机汇聚（ 放宽吸附）
  float local[3] = {(pfF.gunSide++ & 1) ? 7.0f : -7.0f, 4.0f, -1.0f};
  pfJetLocal(pj, local, PF_S_JET_SCALE, b.pos);
  b.prev[0] = b.pos[0]; b.prev[1] = b.pos[1]; b.prev[2] = b.pos[2];
  float axes[3][3];
  pfJetAxes(pj, axes);
  float dx = axes[1][0], dy = axes[1][1], dz = axes[1][2];
  // 准星吸附：机头前方 ~20° 内最近敌机（<=280）→ 弹道指向目标（否则双翼平行弹会打空机身中线目标）
  int best = -1; float bestD2 = 1e9f;
  for (int i = 0; i < PF_FOE_MAX; i++) {
    if (!pfF.foes[i].alive) continue;
    float fx = pfF.foes[i].pos[0] - b.pos[0], fy = pfF.foes[i].pos[1] - b.pos[1], fz = pfF.foes[i].pos[2] - b.pos[2];
    float fx2 = fx * fx + fy * fy + fz * fz;
    if (fx2 < 25.0f || fx2 > 280.0f * 280.0f) continue;
    float fl = sqrtf(fx2);
    float dot = (fx * dx + fy * dy + fz * dz) / fl;
    if (dot < 0.94f) continue;   // ~20deg（覆盖翼尖机炮横向偏置）
    if (fx2 < bestD2) { bestD2 = fx2; best = i; }
  }
  if (best >= 0) {
    float fx = pfF.foes[best].pos[0] - b.pos[0], fy = pfF.foes[best].pos[1] - b.pos[1], fz = pfF.foes[best].pos[2] - b.pos[2];
    float fl = sqrtf(fx * fx + fy * fy + fz * fz) + 0.0001f;
    dx = fx / fl; dy = fy / fl; dz = fz / fl;
  }
  b.vel[0] = dx * PF_PB_SPEED + pj.vel[0];
  b.vel[1] = dy * PF_PB_SPEED + pj.vel[1];
  b.vel[2] = dz * PF_PB_SPEED;
  b.life = PF_PB_LIFE;
  b.life0 = PF_PB_LIFE;
  b.alive = 1;
}

static void pfSpawnEnemyBullet(const PfFoe &f) {
  int slot = -1;
  for (int i = 0; i < PF_EB_MAX; i++) if (!pfF.eb[i].alive) { slot = i; break; }
  if (slot < 0) return;
  const PfJet &pj = pfF.jets[0];
  PfBullet &b = pfF.eb[slot];
  const float fs = sinf(f.yaw), fc = cosf(f.yaw);
  b.pos[0] = f.pos[0] + fs * 3.0f;
  b.pos[1] = f.pos[1] - fc * 3.0f;
  b.pos[2] = f.pos[2] - 0.5f;
  b.prev[0] = b.pos[0]; b.prev[1] = b.pos[1]; b.prev[2] = b.pos[2];
  float dx = pj.pos[0] - b.pos[0], dy = pj.pos[1] - b.pos[1], dz = pj.pos[2] - b.pos[2];
  float dist = sqrtf(dx * dx + dy * dy + dz * dz);
  // 降难：提前量系数 0.55→0.32、散布 0.045→0.07、弹速 175→120（叠加敌机速度后约 190）
  float lead = dist / (PF_EB_SPEED + f.speed + 0.001f) * 0.32f;
  dx += pj.vel[0] * lead; dy += pj.vel[1] * lead; dz += pfF.climbVel * lead * 0.35f;
  float len = sqrtf(dx * dx + dy * dy + dz * dz);
  if (len < 0.0001f) { dx = pj.pos[0] - b.pos[0]; dy = pj.pos[1] - b.pos[1]; dz = 0.0f; len = sqrtf(dx * dx + dy * dy) + 0.0001f; }
  dx /= len; dy /= len; dz /= len;
  const uint32_t h = pfHash8((uint32_t)(slot * 53 + 11 + (int)(pfF.time * 13.0f)));
  const float spread = ((float)h / 255.0f - 0.5f) * 0.07f;
  dx += fc * spread; dy += (fs) * spread * 0.3f;
  len = sqrtf(dx * dx + dy * dy + dz * dz) + 0.0001f;
  b.vel[0] = dx / len * PF_EB_SPEED + fs * f.speed;
  b.vel[1] = dy / len * PF_EB_SPEED - fc * f.speed;
  b.vel[2] = dz / len * PF_EB_SPEED;
  b.life = PF_EB_LIFE;
  b.life0 = PF_EB_LIFE;
  b.alive = 1;
  Serial.printf("[pf] foe fire dist=%.0f\n", dist);
}

// 敌机追踪导弹（数量上限 PF_EMSL_MAX，由敌机在远距离锁定后发射）
static int pfEnemyMissileCount() {
  int n = 0;
  if (!gPfFlight) return 0;
  for (int i = 0; i < PF_EMSL_MAX; i++) if (pfF.emsl[i].alive) n++;
  return n;
}
static bool pfSpawnEnemyMissile(const PfFoe &f) {
  if (!gPfFlight || pfF.gameOver) return false;
  int slot = -1;
  for (int i = 0; i < PF_EMSL_MAX; i++) if (!pfF.emsl[i].alive) { slot = i; break; }
  if (slot < 0) return false;
  PfEMissile &m = pfF.emsl[slot];
  const PfJet &pj = pfF.jets[0];
  const float fs = sinf(f.yaw), fc = cosf(f.yaw);
  m.pos[0] = f.pos[0] + fs * 4.0f;
  m.pos[1] = f.pos[1] - fc * 4.0f;
  m.pos[2] = f.pos[2] - 0.6f;
  m.prev[0] = m.pos[0]; m.prev[1] = m.pos[1]; m.prev[2] = m.pos[2];
  float dx = pj.pos[0] - m.pos[0], dy = pj.pos[1] - m.pos[1], dz = pj.pos[2] - m.pos[2];
  float dist = sqrtf(dx * dx + dy * dy + dz * dz) + 0.0001f;
  float spd = 112.0f + 2.0f * (float)pfF.level;
  if (spd > 124.0f) spd = 124.0f;
  if (f.kind == 1) spd += 4.0f;
  const float lead = dist / spd * 0.36f;
  dx += pj.vel[0] * lead; dy += pj.vel[1] * lead; dz += pfF.climbVel * lead * 0.35f;
  float len = sqrtf(dx * dx + dy * dy + dz * dz) + 0.0001f;
  m.dir[0] = dx / len; m.dir[1] = dy / len; m.dir[2] = dz / len;
  m.speed = spd; m.life = 6.5f; m.age = 0.0f; m.src = 1; m.alive = 1;
  pfF.emLaunchCd = 1.9f;
  pfAudioPushEv(PF_AUD_EV_EMSL);
  Serial.printf("[pf] enemy missile launch dist=%.0f spd=%.0f\n", dist, spd);
  return true;
}

static int pfAliveFoes() {
  int n = 0;
  if (!gPfFlight) return 0;
  for (int i = 0; i < PF_FOE_MAX; i++) if (pfF.foes[i].alive) n++;
  return n;
}

static int pfFoeCap() {
  int extra = pfF.kills / PF_LEVEL_STEP;
  if (extra < 0) extra = 0;
  if (extra > PF_FOE_MAX - 3) extra = PF_FOE_MAX - 3;
  return 3 + extra;
}

// 降难：敌速 70 + 6*(level-1)，上限 96（低于玩家巡航 92 加速上限 165，便于追上/绕后）
static float pfFoeSpeed(int level) {
  if (level < 1) level = 1;
  float v = 70.0f + 6.0f * (float)(level - 1);
  return v > 96.0f ? 96.0f : v;
}

// 生成 1 架敌机到空闲槽（无尽巡逻：不再整波清空，击杀/升关后按冷却补充）
static bool pfSpawnFoe() {
  if (!gPfFlight) return false;
  int slot = -1;
  for (int i = 0; i < PF_FOE_MAX; i++) if (!pfF.foes[i].alive) { slot = i; break; }
  if (slot < 0) return false;
  PfFoe &f = pfF.foes[slot];
  memset(&f, 0, sizeof(f));
  const PfJet &pj = pfF.jets[0];
  const int seq = pfF.spawnSeq++;
  float ang;
  if (seq == 0) ang = 0.0f;
  else {
    const int k = (seq + 1) / 2;
    const float side = (seq & 1) ? 1.0f : -1.0f;
    ang = side * (0.35f + 0.22f * (float)(k & 3));
    if (ang > 1.05f) ang = 1.05f; else if (ang < -1.05f) ang = -1.05f;
  }
  // 降难：生成距离 150..199 → 230..299，且初始航向大致与玩家同向（前方/侧前方巡逻），
  // 不再贴脸迎头；配合更慢转向，玩家更容易咬尾攻击。
  const float dist = 230.0f + (float)((seq * 37) % 70);
  const float yawA = pj.yaw + ang;
  const float x = pj.pos[0] + sinf(yawA) * dist;
  const float y = pj.pos[1] - cosf(yawA) * dist;
  float alt = pj.pos[2] + (float)((seq % 3) - 1) * 8.0f + 4.0f;
  const float ground = (float)pfWorldHeight(pfFloorI(x), pfFloorI(y)) + 16.0f;
  if (alt < ground) alt = ground;
  if (alt > 250.0f) alt = 250.0f;
  // 王牌敌机：L2+ 每第 4 架且场上无王牌时出现（金涂装/6HP/更快/连发/双倍分）
  bool wantAce = (pfF.level >= 2) && (((seq + 1) % 4) == 0);
  if (wantAce) {
    for (int i = 0; i < PF_FOE_MAX; i++)
      if (pfF.foes[i].alive && pfF.foes[i].kind == 1) { wantAce = false; break; }
  }
  f.kind = wantAce ? 1 : 0;
  f.pos[0] = x; f.pos[1] = y; f.pos[2] = alt;
  f.yaw = pfWrapPi(pj.yaw + ang * 0.6f);
  f.roll = 0.0f; f.pitch = 0.0f;
  f.speed = pfFoeSpeed(pfF.level) + (wantAce ? 8.0f : 0.0f);
  if (f.speed > 104.0f) f.speed = 104.0f;
  f.maxHp = 3.0f + (pfF.level >= 3 ? 1.0f : 0.0f) + (pfF.level >= 6 ? 1.0f : 0.0f);
  if (f.maxHp > 5.0f) f.maxHp = 5.0f;
  if (wantAce) f.maxHp = 6.0f;
  f.hp = f.maxHp;
  f.fireCd = (wantAce ? 1.2f : 1.8f) + (float)(pfHash8((uint32_t)(seq * 41 + 13)) & 63) * 0.008f;
  f.phase = 0;
  f.breakT = 0.0f;
  f.breakDir = (seq & 1) ? 1.0f : -1.0f;
  f.dbgHeld = 0;
  f.speedBase = f.speed;
  // 敌机导弹冷却（L1 约 4.6–5.8s，L2+ 更快，王牌约 2.8–3.7s）
  f.mslCd = (wantAce ? 2.8f : (pfF.level >= 2 ? 3.6f : 4.6f)) +
            (float)(pfHash8((uint32_t)(seq * 29 + 3)) & 31) * 0.04f;
  f.mslAim = 0.0f;
  f.age = 0.0f;
  f.alive = 1;
  return true;
}

static void pfSpawnInitialFoes() {
  pfF.spawnSeq = 0;
  pfF.spawnT = 0.0f;
  const int n = pfFoeCap();
  for (int i = 0; i < n; i++) pfSpawnFoe();
  Serial.printf("[pf] patrol start level=%d foes=%d cap=%d\n", pfF.level, pfAliveFoes(), n);
}

static void pfRestartGame() {
  if (!gPfFlight) return;
  pfResetCombat();
  pfF.hp = PF_PLAYER_MAX_HP;
  pfF.missiles = PF_MSL_START;
  pfF.invulnT = 1.5f;
  pfF.altitudeGoal = pfF.jets[0].pos[2];
  snprintf(pfF.banner, sizeof(pfF.banner), "LEVEL 1");
  pfF.bannerT = 1.4f;
  pfSpawnInitialFoes();
  Serial.println("[pf] restart");
}

static void pfCombatUpdate(float dt) {
  if (!gPfFlight) return;
  if (pfF.invulnT > 0.0f) pfF.invulnT -= dt;
  if (pfF.hurtT > 0.0f) pfF.hurtT -= dt;
  if (pfF.shakeT > 0.0f) { pfF.shakeT -= dt; if (pfF.shakeT < 0.0f) pfF.shakeT = 0.0f; }
  if (pfF.comboT > 0.0f) { pfF.comboT -= dt; if (pfF.comboT <= 0.0f) { pfF.comboT = 0.0f; pfF.combo = 0; } }
  for (int i = 0; i < PF_POPUP_MAX; i++) {
    if (!pfF.popups[i].alive) continue;
    pfF.popups[i].age += dt;
    if (pfF.popups[i].age >= 0.9f) pfF.popups[i].alive = 0;
  }
  // 补给掉落物：短暂漂浮后加速吸附玩家并拾取
  for (int i = 0; i < PF_DROP_MAX; i++) {
    PfDrop &d = pfF.drops[i];
    if (!d.alive) continue;
    d.age += dt;
    if (d.age >= 6.0f) { d.alive = 0; continue; }
    if (pfF.gameOver) continue;
    const PfJet &pj0 = pfF.jets[0];
    float ddx = pj0.pos[0] - d.pos[0], ddy = pj0.pos[1] - d.pos[1], ddz = pj0.pos[2] - d.pos[2];
    float dist = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz);
    if (d.age > 0.35f && dist > 0.01f) {
      float spd = 70.0f + (d.age - 0.35f) * 90.0f;
      if (spd > 240.0f) spd = 240.0f;
      float step = spd * dt;
      if (step >= dist) { d.pos[0] = pj0.pos[0]; d.pos[1] = pj0.pos[1]; d.pos[2] = pj0.pos[2]; dist = 0.0f; }
      else { d.pos[0] += ddx / dist * step; d.pos[1] += ddy / dist * step; d.pos[2] += ddz / dist * step; dist -= step; }
    }
    if (dist < 11.0f) {
      d.alive = 0;
      if (d.kind == 0) {
        if (pfF.hp < PF_PLAYER_MAX_HP) { pfF.hp++; pfPopupAdd(pj0.pos, "HP+1", pfRgb565(120, 255, 140)); }
        else { pfF.score += 50; pfPopupAdd(pj0.pos, "+50", 0xFFFB); }
      } else {
        if (pfF.missiles < PF_MSL_MAX_AMMO) { pfF.missiles++; pfPopupAdd(pj0.pos, "MSL+1", pfRgb565(255, 220, 110)); }
        else { pfF.score += 50; pfPopupAdd(pj0.pos, "+50", 0xFFFB); }
      }
      pfAudioPushEv(PF_AUD_EV_PICKUP);
      Serial.printf("[pf] pickup kind=%d hp=%d msl=%d score=%d\n", (int)d.kind, pfF.hp, pfF.missiles, pfF.score);
    }
  }
  if (pfF.dodgeCd > 0.0f) pfF.dodgeCd -= dt;
  if (pfF.dodgeInvT > 0.0f) pfF.dodgeInvT -= dt;
  if (pfF.loopCd > 0.0f) pfF.loopCd -= dt;
  if (pfF.emLaunchCd > 0.0f) pfF.emLaunchCd -= dt;
  if (pfF.gunCd > 0.0f) pfF.gunCd -= dt;
  if (pfF.muzzleT > 0.0f) pfF.muzzleT -= dt;
  if (pfF.aimFlashT > 0.0f) pfF.aimFlashT -= dt;
  if (pfF.bannerT > 0.0f) pfF.bannerT -= dt;
  for (int i = 0; i < PF_BOOM_MAX; i++) {
    if (!pfF.booms[i].alive) continue;
    pfF.booms[i].age += dt;
    if (pfF.booms[i].age >= pfF.booms[i].dur) pfF.booms[i].alive = 0;
  }
  if (pfF.gameOver) { pfF.emCount = 0; pfF.emDist = 9999.0f; pfF.emLock = 0.0f; return; }

  PfJet &pj = pfF.jets[0];
  pfF.emLock = 0.0f; pfF.emLockFoe = -1;

  // --- 机炮 ---
  if (gPfGunHeld && pfF.gunCd <= 0.0f) {
    pfSpawnPlayerBullet();
    pfF.gunCd = 0.060f;   // Cannon fire interval
    pfF.muzzleT = 0.06f;
  }

  // --- 导弹锁定（：满绿锁不再自动发射；左半屏双击手动发射）---
  {
    int best = -1;
    float bestScore = 1e9f;
    const float psn = sinf(pj.yaw), pcs = cosf(pj.yaw);
    for (int i = 0; i < PF_FOE_MAX; i++) {
      if (!pfF.foes[i].alive) continue;
      const PfFoe &f = pfF.foes[i];
      const float dx = f.pos[0] - pj.pos[0], dy = f.pos[1] - pj.pos[1], dz = f.pos[2] - pj.pos[2];
      const float distH = sqrtf(dx * dx + dy * dy);
      const float dist = sqrtf(distH * distH + dz * dz);
      if (dist < 24.0f || dist > 300.0f || fabsf(dz) > 52.0f) continue;
      const float fwd = dx * psn - dy * pcs;
      const float right = dx * pcs + dy * psn;
      if (fwd <= 4.0f) continue;
      const float ang = fabsf(atan2f(right, fwd));
      const float elev = atan2f(dz, distH + 0.001f);
      if (ang > 0.44f || fabsf(elev) > 0.46f) continue;
      const float score = ang + fabsf(elev) * 0.5f + dist * 0.0004f;
      if (score < bestScore) { bestScore = score; best = i; }
    }
    if (best >= 0) {
      if (pfF.lockTarget != best) {
        pfF.lockTarget = best; pfF.lockProg = 0.0f; pfF.lockFullT = 0.0f; pfF.lockFired = 0;
      }
      pfF.lockProg += dt / PF_LOCK_TIME;
      if (pfF.lockProg >= 1.0f) {
        if (pfF.lockProg < 1.0f + dt / PF_LOCK_TIME) Serial.printf("[pf] lock green foe=%d\n", best);
        pfF.lockProg = 1.0f;
      }
    } else {
      pfF.lockTarget = -1;
      pfF.lockProg -= dt * 2.0f;
      if (pfF.lockProg < 0.0f) pfF.lockProg = 0.0f;
    }
  }

  // --- 玩家子弹 ---
  for (int i = 0; i < PF_PB_MAX; i++) {
    PfBullet &b = pfF.pb[i];
    if (!b.alive) continue;
    b.prev[0] = b.pos[0]; b.prev[1] = b.pos[1]; b.prev[2] = b.pos[2];
    b.pos[0] += b.vel[0] * dt; b.pos[1] += b.vel[1] * dt; b.pos[2] += b.vel[2] * dt;
    b.life -= dt;
    if (b.life <= 0.0f) { b.alive = 0; continue; }
    // 撞击地形/海面立即消失（不再穿山悬空）
    if (b.pos[2] <= (float)pfWorldHeight(pfFloorI(b.pos[0]), pfFloorI(b.pos[1]))) { b.alive = 0; continue; }
    for (int k = 0; k < PF_FOE_MAX; k++) {
      if (!pfF.foes[k].alive) continue;
      // 命中半径 6 → 7（49.0），配合 ±20° 吸附更好命中
      if (pfSegDist2(b.prev, b.pos, pfF.foes[k].pos) < 49.0f) {
        float hp[3] = {b.pos[0], b.pos[1], b.pos[2]};
        pfHitFoe(k, 1.0f, hp);
        b.alive = 0;
        break;
      }
    }
    // 机炮也可拦截近距敌机导弹（+25 分）
    if (b.alive) {
      for (int k = 0; k < PF_EMSL_MAX; k++) {
        PfEMissile &em = pfF.emsl[k];
        if (!em.alive) continue;
        if (pfSegDist2(b.prev, b.pos, em.pos) < 49.0f) {
          em.alive = 0; b.alive = 0;
          pfBoomAdd(em.pos, 0.42f, 7.0f, 0xFFE0);
          pfF.score += 25;
          pfPopupAdd(em.pos, "INTERCEPT", pfRgb565(150, 255, 200));
          Serial.println("[pf] enemy missile intercepted");
          break;
        }
      }
    }
  }

  // --- 敌机 AI：远距离保持（standoff）/ 相向避让 / 被追逃离 + 敌机导弹锁定 ---
  int aliveFoes = 0;
  for (int i = 0; i < PF_FOE_MAX; i++) {
    PfFoe &f = pfF.foes[i];
    if (!f.alive) continue;
    aliveFoes++;
    f.age += dt;
    const float dx = pj.pos[0] - f.pos[0], dy = pj.pos[1] - f.pos[1], dz = pj.pos[2] - f.pos[2];
    const float distH = sqrtf(dx * dx + dy * dy) + 0.001f;
    const float yawTo = atan2f(dx, -dy);
    float diff = pfWrapPi(yawTo - f.yaw);
    if (f.speedBase < 1.0f) {
      f.speedBase = pfFoeSpeed(pfF.level) + (f.kind == 1 ? 8.0f : 0.0f);
      if (f.speedBase > 104.0f) f.speedBase = 104.0f;
    }
    if (f.mslCd > 0.0f && f.mslCd < 90.0f) f.mslCd -= dt;
    if (f.fireCd > 0.0f) f.fireCd -= dt;
    if (!f.dbgHeld) {
      float baseRate = 0.55f + 0.035f * (float)pfF.level;
      if (baseRate > 0.98f) baseRate = 0.98f;
      if (f.kind == 1) { baseRate *= 1.18f; if (baseRate > 1.12f) baseRate = 1.12f; }
      const float psn = sinf(pj.yaw), pcs = cosf(pj.yaw);
      const float playerToFoeDot = -dx * psn + dy * pcs;                 // 玩家机头方向 · (敌机-玩家)
      const float foeToPlayerDot = dx * sinf(f.yaw) - dy * cosf(f.yaw);  // 敌机机头方向 · (玩家-敌机)
      const float fvx = sinf(f.yaw) * f.speed, fvy = -cosf(f.yaw) * f.speed;
      const float rvx = pj.vel[0] - fvx, rvy = pj.vel[1] - fvy;
      const float closing = -(rvx * dx + rvy * dy) / distH;  // >0 表示双方距离在缩小
      const bool playerChasing = (foeToPlayerDot < 0.0f) && (distH < 165.0f) &&
                                 (playerToFoeDot > 0.45f * distH) && (closing > 4.0f);
      // 相向逼近（对头碰撞航路）：用最近会遇距离提前判断，只对真正会撞上的航路规避，避免放弃远距离攻击
      const float rv2 = rvx * rvx + rvy * rvy;
      float missDist = distH;
      if (rv2 > 1.0f) {
        const float tca = -(dx * rvx + dy * rvy) / rv2;
        if (tca > 0.0f && tca < 3.0f) {
          const float mx = dx + rvx * tca, my = dy + rvy * tca;
          missDist = sqrtf(mx * mx + my * my);
        }
      }
      const bool headOn = (foeToPlayerDot > 0.0f) && (closing > 40.0f) && (distH < 220.0f) &&
                          (distH > 35.0f) && (missDist < 48.0f);
      if (f.phase != 0) {
        f.breakT -= dt;
        if (f.phase == 1 && playerChasing && f.breakT < 0.75f) { f.phase = 2; f.breakT = 1.8f; }
        if (f.breakT <= 0.0f || (f.phase == 2 && distH > 195.0f)) f.phase = 0;
      }
      if (f.phase == 0) {
        if (distH < 92.0f) { f.phase = 1; f.breakT = 1.45f; f.breakDir = (diff >= 0.0f) ? -1.0f : 1.0f; }
        else if (playerChasing) { f.phase = 2; f.breakT = 2.40f; f.breakDir = (f.breakDir >= 0.0f) ? 1.0f : -1.0f; }
        else if (headOn) { f.phase = 1; f.breakT = 1.55f; f.breakDir = (f.breakDir >= 0.0f) ? 1.0f : -1.0f; }
      }
      const bool evading = (f.phase != 0);
      float desiredYaw;
      if (f.phase == 1) {
        // 相向/过近：大角度转向背离玩家并拉升/俯冲分离
        const float off = PF_PI * 0.82f * f.breakDir;
        desiredYaw = yawTo + off;
      } else if (f.phase == 2) {
        // 被追：朝远离玩家方向加力逃逸 + 轻微蛇形
        desiredYaw = yawTo + PF_PI + f.breakDir * 0.18f;
      } else {
        const float orbit = pfClamp((150.0f - distH) / 95.0f, 0.0f, 0.58f) * (f.breakDir >= 0.0f ? 1.0f : -1.0f);
        desiredYaw = yawTo + orbit;
      }
      if (distH < 55.0f && f.phase != 0) desiredYaw = yawTo + PF_PI;
      float tr = baseRate;
      if (f.phase == 1) tr = pfMin(pfMax(baseRate * 1.70f, 1.25f), 1.70f);
      else if (f.phase == 2) tr = pfMin(baseRate * 1.30f, 1.35f);
      if (distH < 60.0f && f.phase != 0) tr = pfMax(tr, 1.55f);
      const float wantDiff = pfWrapPi(desiredYaw - f.yaw);
      f.yaw = pfWrapPi(f.yaw + pfClamp(wantDiff, -tr * dt, tr * dt));
      const float spdFactor = (f.phase == 2) ? 1.36f : ((f.phase == 1) ? 1.28f : 1.0f);
      float spdTarget = f.speedBase * spdFactor;
      const float spdCap = (f.phase == 2) ? 130.0f : 128.0f;
      if (spdTarget > spdCap) spdTarget = spdCap;
      pfFollowStep(&f.speed, spdTarget, 2.4f, dt);
      float altT;
      if (f.phase == 0) altT = pj.pos[2] + sinf(pfF.time * 0.8f + (float)i * 1.7f) * 8.0f;
      else if (f.phase == 1) altT = pj.pos[2] + (f.breakDir >= 0.0f ? 26.0f : -22.0f);
      else altT = pj.pos[2] + (f.breakDir >= 0.0f ? 10.0f : -10.0f);
      pfFollowStep(&f.pos[2], altT, evading ? 2.6f : 1.6f, dt);
      const float fsn = sinf(f.yaw), fcs = cosf(f.yaw);
      f.pos[0] += fsn * f.speed * dt;
      f.pos[1] += -fcs * f.speed * dt;
      const float minAlt = (float)pfWorldHeight(pfFloorI(f.pos[0]), pfFloorI(f.pos[1])) + 14.0f;
      if (f.pos[2] < minAlt) f.pos[2] = minAlt;
      if (f.pos[2] > 280.0f) f.pos[2] = 280.0f;
      const float bankSrc = (f.phase == 0) ? pfWrapPi(yawTo - f.yaw) : (f.breakDir * 0.75f);
      const float bank = pfClamp(bankSrc * 1.1f, -1.0f, 1.0f) * 0.85f;
      pfFollowStep(&f.roll, bank, 4.5f, dt);
      pfFollowStep(&f.pitch, pfClamp(dz * 0.008f, -0.22f, 0.22f), 3.0f, dt);
      // 远距离射击：仅 standoff 且距离 55..175/185；攻击性略增（冷却比 短）
      const float curDiff = fabsf(pfWrapPi(yawTo - f.yaw));
      const float fireRange = (f.kind == 1) ? 185.0f : 175.0f;
      const float fireCone = (f.kind == 1) ? 0.31f : 0.27f;
      if (f.phase == 0 && f.fireCd <= 0.0f && distH >= 70.0f && distH <= fireRange) {
        const float vert = atan2f(dz, distH);
        if (curDiff < fireCone && fabsf(vert) < 0.40f) {
          pfSpawnEnemyBullet(f);
          if (f.kind == 1) pfSpawnEnemyBullet(f);
          const uint32_t fh = pfHash8((uint32_t)(i * 31 + 9 + (int)(pfF.time * 7.0f)));
          f.fireCd = (f.kind == 1 ? pfMax(0.80f, 1.65f - 0.07f * (float)pfF.level) + (float)(fh & 31) * 0.005f
                                  : pfMax(1.05f, 2.15f - 0.08f * (float)pfF.level) + (float)(fh & 63) * 0.006f);
        }
      }
    } else {
      f.speed = 0.0f;
    }
    // 敌机导弹锁定/发射（调试悬停靶仅当 #PF,EMSL 显式开启冷却=0 时参与）
    {
      const float heldNoMsl = (f.dbgHeld != 0) && (f.mslCd > 90.0f) && (f.mslAim <= 0.001f);
      const float aimAng = fabsf(pfWrapPi(yawTo - f.yaw));
      const float vertA = atan2f(dz, distH);
      const bool env = (distH >= 85.0f && distH <= 275.0f && aimAng < 0.36f && fabsf(vertA) < 0.42f && f.phase == 0);
      if (!heldNoMsl && env && f.mslCd <= 0.0f) {
        f.mslAim += dt / (f.kind == 1 ? 0.65f : 0.85f);
        if (f.mslAim > 1.0f) f.mslAim = 1.0f;
        if (f.mslAim >= 1.0f && pfF.emLaunchCd <= 0.0f &&
            pfEnemyMissileCount() < (2 + (pfF.level >= 5 ? 1 : 0))) {
          if (pfSpawnEnemyMissile(f)) {
            f.mslAim = 0.0f;
            const uint32_t mh = pfHash8((uint32_t)(i * 67 + 7 + (int)(pfF.time * 5.0f)));
            f.mslCd = (f.kind == 1 ? 3.6f : pfMax(3.8f, 5.6f - 0.18f * (float)pfF.level)) +
                      (float)(mh & 63) * 0.02f;
          }
        }
      } else {
        f.mslAim -= dt * (f.dbgHeld ? 0.55f : 0.9f);
        if (f.mslAim < 0.0f) f.mslAim = 0.0f;
      }
      if (f.mslAim > pfF.emLock && (f.mslCd <= 0.0f || f.dbgHeld)) {
        pfF.emLock = f.mslAim; pfF.emLockFoe = i;
      }
    }
  }

  for (int i = 0; i < PF_EB_MAX; i++) {
    PfBullet &b = pfF.eb[i];
    if (!b.alive) continue;
    b.prev[0] = b.pos[0]; b.prev[1] = b.pos[1]; b.prev[2] = b.pos[2];
    b.pos[0] += b.vel[0] * dt; b.pos[1] += b.vel[1] * dt; b.pos[2] += b.vel[2] * dt;
    b.life -= dt;
    if (b.life <= 0.0f) { b.alive = 0; continue; }
    if (b.pos[2] <= (float)pfWorldHeight(pfFloorI(b.pos[0]), pfFloorI(b.pos[1]))) { b.alive = 0; continue; }
    if (pfSegDist2(b.prev, b.pos, pj.pos) < 11.6f) {
      b.alive = 0;
      pfDamagePlayer();
    }
  }

  // --- 追踪导弹 ---
  for (int i = 0; i < PF_MSL_MAX; i++) {
    PfMissile &m = pfF.ms[i];
    if (!m.alive) continue;
    m.prev[0] = m.pos[0]; m.prev[1] = m.pos[1]; m.prev[2] = m.pos[2];
    m.age += dt; m.life -= dt;
    if (m.life <= 0.0f) { m.alive = 0; continue; }
    if (m.target >= 0 && m.target < PF_FOE_MAX && pfF.foes[m.target].alive) {
      const PfFoe &f = pfF.foes[m.target];
      float dx = f.pos[0] - m.pos[0], dy = f.pos[1] - m.pos[1], dz = f.pos[2] - m.pos[2];
      float len = sqrtf(dx * dx + dy * dy + dz * dz) + 0.0001f;
      const float k = 1.0f - expf(-dt * 5.0f);
      m.dir[0] += (dx / len - m.dir[0]) * k;
      m.dir[1] += (dy / len - m.dir[1]) * k;
      m.dir[2] += (dz / len - m.dir[2]) * k;
      len = sqrtf(m.dir[0] * m.dir[0] + m.dir[1] * m.dir[1] + m.dir[2] * m.dir[2]) + 0.0001f;
      m.dir[0] /= len; m.dir[1] /= len; m.dir[2] /= len;
    }
    const float spd = 240.0f;
    m.pos[0] += m.dir[0] * spd * dt; m.pos[1] += m.dir[1] * spd * dt; m.pos[2] += m.dir[2] * spd * dt;
    bool hit = false;
    for (int k = 0; k < PF_FOE_MAX; k++) {
      if (!pfF.foes[k].alive) continue;
      if (pfSegDist2(m.prev, m.pos, pfF.foes[k].pos) < 42.0f) {
        float hp[3] = {pfF.foes[k].pos[0], pfF.foes[k].pos[1], pfF.foes[k].pos[2]};
        pfBoomBurst(hp, 4, 11.0f);
        pfHitFoe(k, 4.0f, hp);
        hit = true;
        break;
      }
    }
    if (hit) { m.alive = 0; continue; }
    // 近炸：离目标极近也引爆
    if (m.target >= 0 && m.target < PF_FOE_MAX && pfF.foes[m.target].alive) {
      const PfFoe &f = pfF.foes[m.target];
      const float dx = f.pos[0] - m.pos[0], dy = f.pos[1] - m.pos[1], dz = f.pos[2] - m.pos[2];
      if (dx * dx + dy * dy + dz * dz < 49.0f) {
        float hp[3] = {f.pos[0], f.pos[1], f.pos[2]};
        pfBoomBurst(hp, 4, 11.0f);
        pfHitFoe(m.target, 4.0f, hp);
        m.alive = 0;
      }
    }
  }

  // --- 敌机追踪导弹：限转率追踪、地形自毁、闪避判定（dodgeInvT>0 且近距=闪躲成功）---
  for (int i = 0; i < PF_EMSL_MAX; i++) {
    PfEMissile &m = pfF.emsl[i];
    if (!m.alive) continue;
    m.prev[0] = m.pos[0]; m.prev[1] = m.pos[1]; m.prev[2] = m.pos[2];
    m.age += dt; m.life -= dt;
    if (m.life <= 0.0f) { m.alive = 0; continue; }
    float dx = pj.pos[0] - m.pos[0], dy = pj.pos[1] - m.pos[1], dz = pj.pos[2] - m.pos[2];
    float dist = sqrtf(dx * dx + dy * dy + dz * dz) + 0.0001f;
    const float desired[3] = {dx / dist, dy / dist, dz / dist};
    const float dot = pfClamp(m.dir[0] * desired[0] + m.dir[1] * desired[1] + m.dir[2] * desired[2], -1.0f, 1.0f);
    float maxTurn = (0.95f + 0.025f * (float)pfF.level) * dt;
    if (maxTurn > 0.10f) maxTurn = 0.10f;
    if (dot < 0.9995f) {
      const float ang = acosf(dot);
      if (ang <= maxTurn) {
        m.dir[0] = desired[0]; m.dir[1] = desired[1]; m.dir[2] = desired[2];
      } else {
        const float px = desired[0] - m.dir[0] * dot;
        const float py = desired[1] - m.dir[1] * dot;
        const float pz = desired[2] - m.dir[2] * dot;
        const float pl = sqrtf(px * px + py * py + pz * pz);
        if (pl > 0.0001f) {
          const float cs = cosf(maxTurn), sn = sinf(maxTurn);
          const float nx = (m.dir[0] * cs + (px / pl) * sn);
          const float ny = (m.dir[1] * cs + (py / pl) * sn);
          const float nz = (m.dir[2] * cs + (pz / pl) * sn);
          const float nl = sqrtf(nx * nx + ny * ny + nz * nz) + 0.0001f;
          m.dir[0] = nx / nl; m.dir[1] = ny / nl; m.dir[2] = nz / nl;
        }
      }
    }
    m.pos[0] += m.dir[0] * m.speed * dt;
    m.pos[1] += m.dir[1] * m.speed * dt;
    m.pos[2] += m.dir[2] * m.speed * dt;
    if (m.pos[2] <= (float)pfWorldHeight(pfFloorI(m.pos[0]), pfFloorI(m.pos[1]))) {
      m.alive = 0; pfBoomAdd(m.pos, 0.35f, 6.0f, 0xFB40); continue;
    }
    const float seg2 = pfSegDist2(m.prev, m.pos, pj.pos);
    // 闪避判定：玩家刚执行闪避（dodgeInvT>0）且导弹接近 48 单位内 → 判定闪躲成功，导弹自毁，+50 分
    if (pfF.dodgeInvT > 0.0f && (seg2 < 48.0f * 48.0f || dist < 48.0f)) {
      m.alive = 0;
      pfF.evaded++;
      pfF.score += 50;
      pfPopupAdd(pj.pos, "EVADED!", pfRgb565(150, 255, 200));
      pfAudioPushEv(PF_AUD_EV_EVADE);
      pfBoomAdd(m.pos, 0.42f, 7.0f, 0xFFE0);
      Serial.printf("[pf] enemy missile evaded dodgeDist=%.0f score=%d evaded=%d\n", dist, pfF.score, pfF.evaded);
      continue;
    }
    if (seg2 < 90.0f) {
      m.alive = 0;
      pfBoomBurst(pj.pos, 4, 8.0f);
      const bool applied = pfDamagePlayer();
      Serial.printf("[pf] enemy missile hit applied=%d hp=%d\n", (int)applied, pfF.hp);
      continue;
    }
  }
  pfF.emCount = 0; pfF.emDist = 9999.0f; pfF.emBearing = 0.0f;
  for (int i = 0; i < PF_EMSL_MAX; i++) {
    const PfEMissile &m = pfF.emsl[i];
    if (!m.alive) continue;
    pfF.emCount++;
    const float ddx = m.pos[0] - pj.pos[0], ddy = m.pos[1] - pj.pos[1], ddz = m.pos[2] - pj.pos[2];
    const float d = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz);
    if (d < pfF.emDist) {
      pfF.emDist = d;
      const float pfjx = ddx * sinf(pj.yaw) - ddy * cosf(pj.yaw);
      const float pfjr = ddx * cosf(pj.yaw) + ddy * sinf(pj.yaw);
      pfF.emBearing = atan2f(pfjr, pfjx);
    }
  }

  if (aliveFoes < pfFoeCap()) {
    pfF.spawnT -= dt;
    if (pfF.spawnT <= 0.0f) {
      if (pfSpawnFoe()) {
        const float step = (float)(pfF.level - 1) * 0.10f;
        pfF.spawnT = pfMax(1.2f, 2.4f - step);   // 降难：L1 2.4s → L5+ 1.2s（原 2.0s→0.9s）
        Serial.printf("[pf] spawn foe L=%d foes=%d/%d next=%.2f\n", pfF.level, pfAliveFoes(), pfFoeCap(), pfF.spawnT);
      } else {
        pfF.spawnT = 0.25f;
      }
    }
  } else if (pfF.spawnT < 0.0f) {
    pfF.spawnT = 0.0f;
  }
}

static void pfAdvanceFlight(uint32_t dtMs) {
  if (dtMs == 0) return;
  if (dtMs > 50) dtMs = 50;
  pfF.elapsedMs += dtMs;
  float now = (float)pfF.elapsedMs / 1000.0f;
  float dt = now - pfF.time;
  if (dt <= 0.0f) return;
  PfProjection prev = pfFlightProjection(PF_W, PF_H);
  pfF.time = now;
  // IMU 模式下触屏只做动作键（GUN/DODGE/MSL），不再驱动旧指针；关闭 IMU 时回退 指针
  if (gPfImuOn) {
    pfF.ctl.hasPointer = false;
    pfF.ctl.holding = false;
    const unsigned long boostNow = millis();
    gPfBoostHeld = gPfTDown && gPfTouchZone == 2 && !gPfRightGestureUsed && !gPfRightSwiped && !pfF.gameOver &&
                   (unsigned long)(boostNow - gPfTouchDownMs) >= PF_BOOST_HOLD_MS;
  } else if (gPfTouchActive) {
    pfControlsPoint((float)gPfTouchGX, (float)gPfTouchGY);
  } else {
    pfF.ctl.hasPointer = false;
    pfReleasePointer(true);
  }
  bool ready = pfUpdateThrust(dt);
  float clearance = pfClamp(PF_S_CLEARANCE, 2.0f, 60.0f);
  pfUpdateTerrainFloor(clearance, dt);
  float ceiling = pfMax(pfMax(pfF.floorH, PF_S_ALTITUDE), pfClamp(PF_S_CEILING, 20.0f, 900.0f));
  float climbRate = pfF.speed * 0.55f;
  float turnRate = pfMax(PF_S_AGILITY, 0.1f);
  if (gPfImuOn && gPfImuCalOk && !pfF.gameOver && ready) {
    // IMU 俯仰驱动高度目标（松手保持高度）； 已在 pfImuPoll 中反向（imuPitch>0 爬升 / <0 俯冲）
    pfF.altitudeGoal = pfClamp(pfF.altitudeGoal + pfF.imuPitch * 42.0f * dt,
                               pfF.floorH + 1.0f, ceiling - 1.0f);
  }
  float turn = 0.0f; bool flown = false;
  pfSteering(ready, prev, PF_W, PF_H, clearance, ceiling, climbRate, turnRate, dt, &turn, &flown);
  float sn = 0.0f, cs = 1.0f;
  pfMovePlayer(dt, turn, flown, clearance, ceiling, climbRate, turnRate, &sn, &cs);
  pfMoveFormation(sn, cs, clearance, dt);
  pfRecordTrajectories(turnRate, dt);
  pfEmitSmoke(dt);
  pfFollowCamera(prev, sn, cs, dt);
  pfCombatUpdate(dt);
  pfF.hintTime += dt;
  pfAudioUpdate();
}

// ---------------------------------------------------------------------------
// Rendering helpers
// ---------------------------------------------------------------------------
static inline __attribute__((always_inline)) void pfWriteSpan(int x, int y0, int y1, uint16_t color, float depth, bool thin) {
  int first = y0 < 0 ? 0 : y0;
  int end = y1 > PF_H ? PF_H : y1;
  if (x < 0 || x >= PF_W || first >= end) return;
  if (thin && ((x ^ first) & 1) == 0) {
    first++;
    if (first >= end) return;
  }
  int step = thin ? 2 : 1;
  const int16_t zq = pfZq(depth);
  for (int y = first; y < end; y += step) {
    int at = y * PF_W + x;
    if (zq < pfZ[at]) { pfZ[at] = zq; pfFb[at] = color; }
  }
}

struct PfPreparedTerrain {
  float base[2], drift[2], cloudSun[2];
  int driftX, driftY, cloudSunX, cloudSunY;   // pre-truncated integers (hot loop avoids floorf)
  struct { float center[2], sinv, cosv, span; } shadows[3];
  int shadowCount;
  float shadowBounds[4];
  float jetScale, reach;
  float water[3];
  int rank;
};

static void pfPrepareTerrain(const PfProjection &pr, const PfPalette &pal, PfPreparedTerrain &pt) {
  const float period = (float)PF_PERIOD;
  pt.base[0] = pfModPos(pr.pos[0], period) + period * 2.0f;
  pt.base[1] = pfModPos(pr.pos[1], period) + period * 2.0f;
  pt.reach = (float)PF_JET_L * 0.75f * PF_S_JET_SCALE + 3.0f;
  float displacement[2] = {pal.sun[0] * PF_MAX_HEIGHT, pal.sun[1] * PF_MAX_HEIGHT};
  pt.shadowBounds[0] = pt.shadowBounds[1] = PF_BIG;
  pt.shadowBounds[2] = pt.shadowBounds[3] = -PF_BIG;
  pt.shadowCount = 0;
  for (int i = 0; i < pfF.count; i++) {
    const PfJet &jet = pfF.jets[i];
    float center[2];
    for (int axis = 0; axis < 2; axis++)
      center[axis] = pt.base[axis] + jet.pos[axis] - pr.pos[axis] + pal.sun[axis] * jet.pos[2];
    float sn = sinf(jet.yaw), cs = cosf(jet.yaw);
    float bank = jet.roll - pfStuntSpin(jet);
    float span = pfMax(fabsf(cosf(bank)), 0.3f) * PF_S_JET_SCALE;
    int si = pt.shadowCount++;
    pt.shadows[si].center[0] = center[0];
    pt.shadows[si].center[1] = center[1];
    pt.shadows[si].sinv = sn; pt.shadows[si].cosv = cs; pt.shadows[si].span = span;
    for (int axis = 0; axis < 2; axis++) {
      float farv = center[axis] - displacement[axis];
      float lo = pfMin(center[axis], farv) - pt.reach;
      float hi = pfMax(center[axis], farv) + pt.reach;
      pt.shadowBounds[axis] = pfMin(pt.shadowBounds[axis], floorf(lo));
      pt.shadowBounds[axis + 2] = pfMax(pt.shadowBounds[axis + 2], ceilf(hi));
    }
  }
  pt.drift[0] = fmodf(pfF.time * 7.0f, (float)PF_CLOUD_PERIOD);
  pt.drift[1] = fmodf(pfF.time * 3.0f, (float)PF_CLOUD_PERIOD);
  if (pt.drift[0] < 0) pt.drift[0] += PF_CLOUD_PERIOD;
  if (pt.drift[1] < 0) pt.drift[1] += PF_CLOUD_PERIOD;
  pt.cloudSun[0] = pal.sun[0] * PF_CLOUD_ALT;
  pt.cloudSun[1] = pal.sun[1] * PF_CLOUD_ALT;
  pt.driftX = (int)pt.drift[0];
  pt.driftY = (int)pt.drift[1];
  pt.cloudSunX = (int)pt.cloudSun[0];
  pt.cloudSunY = (int)pt.cloudSun[1];
  pt.jetScale = PF_S_JET_SCALE;
  static const float rates[3] = {36.0f, 6.0f, 4.0f};
  for (int i = 0; i < 3; i++) pt.water[i] = (float)((int)(pfF.time * rates[i]) & 1023);
  pt.rank = (int)(pfClamp(PF_S_CLOUDS, 0.0f, 1.0f) * 16.0f + 0.5f);
}

static inline int pfHeightPx(float origin, float scale, float h) {
  return (int)(origin - scale * h);   // trunc cast (hot path; no libm floorf call)
}

static inline float pfRayStep(float invScale, float rows, float invRows, float denominator) {
  // perf: 4.4 -> 5.2 (terrain rows ~-15%, horizontal spans still fill gaps seamlessly);
  // keeps 180x180 2x2 point-to-point output while restoring steady 25fps pacing.
  float widthStep = 5.2f * denominator * invScale;
  float step = (rows == 0.0f) ? widthStep : pfMin(5.2f * denominator * denominator * invRows, widthStep);
  return pfMax(step, 0.5f);
}

struct PfRowState {
  float fogStart, far;
  float fog;          // 0..1
  bool castShadows;
  bool perspective;
  float depth, pixelWidth;
};

static inline __attribute__((always_inline)) uint16_t pfFogShade(uint16_t color, const PfPalette &pal, const PfRowState &rs) {
  if (rs.fog <= 0.0f) return color;
  return pfBlend565(color, pal.haze, rs.fog);
}

static void pfCloudSlab(int x, float curOrigin, float curScale, float prevOrigin, float prevScale,
                        float depth, int thick, int edge, const PfPalette &pal, const PfRowState &rs) {
  float base = PF_CLOUD_ALT;
  float step = 1.0f;
  int count = thick - 1;
  float topH = base + step * (float)count;
  // perf: if even the slab's top edge sits inside the already-filled column region
  // (y >= edge), every span pixel is behind a nearer surface and would only burn PSRAM z reads.
  int topPx = (int)(curOrigin - curScale * topH);
  if (topPx >= edge || topPx >= PF_H) return;
  uint16_t topColor = pfFogShade(pal.cloud_top[thick - 1], pal, rs);
  uint16_t underColor = pfFogShade(pal.cloud_under, pal, rs);
  pfWriteSpan(x, pfHeightPx(curOrigin, curScale, topH), pfHeightPx(prevOrigin, prevScale, topH), topColor, depth, count == 0);
  pfWriteSpan(x, pfHeightPx(prevOrigin, prevScale, base), pfHeightPx(curOrigin, curScale, base), underColor, depth, count == 0);
  for (int i = count - 1; i >= 0; i--) {
    float height = base + step * (float)i;
    uint16_t wall = pfFogShade(pal.cloud_wall[i], pal, rs);
    pfWriteSpan(x, pfHeightPx(prevOrigin, prevScale, height + step), pfHeightPx(prevOrigin, prevScale, height), wall, depth, false);
  }
}

// with the Pixel Flight Landscape surface (landscape.rs).
static void pfDrawWorld(const PfProjection &pr, const PfPreparedTerrain &pt, const PfPalette &pal) {
  const float left = 0.0f, right = (float)PF_W, bottom = (float)PF_H;
  const float low = 0.0f, high = PF_MAX_HEIGHT;
  const float scale = pr.scale, slope = pr.slope;
  const float cx = pr.center[0], cy = pr.center[1];
  const float persp = pr.persp;
  if (scale <= 0.0f) return;
  const float invScale = pfRecip(scale);
  const float far = 1500.0f + pr.pos[2] * 3.0f;
  const float altitude = pr.pos[2];
  bool perspective = persp > 0.0f;
  float nearD = -1.0e6f;
  if (perspective) nearD = pfMax(nearD, -0.85f / persp);
  bool aboveGround = !perspective || (altitude + slope / persp > high + 1.0f);
  float below = bottom - cy;
  float dn = scale * slope + persp * below;
  float depth = (aboveGround && dn > 0.0f) ? pfMax(nearD, (scale * (altitude - high) - below) / dn - 2.0f) : nearD;
  float above = cy - 0.0f + 2.0f;
  float slopePx = scale * slope;
  float end = (slopePx > persp * above) ? pfMin(far, (scale * (altitude - low) + above) / (slopePx - persp * above)) : far;
  if (depth >= end) return;
  float denominator = 1.0f + persp * depth;
  float rows = scale * (slope + persp * altitude);
  if (denominator <= 0.0f) return;

  float rowScale = scale / denominator;
  float rowOrigin = cy - rowScale * (slope * depth - altitude);
  bool ortho = !perspective;
  const float invRows = (rows != 0.0f) ? pfRecip(rows) : 0.0f;
  float orthoStep = ortho ? pfRayStep(invScale, rows, invRows, 1.0f) : 0.0f;
  float orthoWidth = ortho ? invScale : 0.0f;
  float minY = (rowScale >= 0.0f) ? rowOrigin - rowScale * high : rowOrigin - rowScale * low;
  float prevOrigin = rowOrigin, prevScale = rowScale;
  int openCols = PF_W;
  float siny = sinf(pr.yaw), cosy = cosf(pr.yaw);
  float fogStart = perspective ? (300.0f + altitude * 2.0f) : PF_BIG;
  const float invFogRange = perspective ? pfRecip(far - fogStart) : 0.0f;

  pfStatRows = 0; pfStatSamples = 0;
  while (depth < end && openCols > 0) {
    float step = ortho ? orthoStep : pfRayStep(invScale, rows, invRows, denominator);
    if (depth > 1.0e9f - step) break;
    depth += step;
    pfStatRows++; pfStatSamples += PF_W;
    float pScale = rowScale, pOrigin = rowOrigin;
    float newScale;
    if (ortho) newScale = pScale;
    else {
      denominator = 1.0f + persp * depth;
      if (denominator <= 0.0f) break;
      newScale = scale * pfRecip(denominator);
    }
    float newOrigin = cy - newScale * (slope * depth - altitude);
    float prevMin = minY;
    rowScale = newScale; rowOrigin = newOrigin;
    minY = (rowScale >= 0.0f) ? rowOrigin - rowScale * high : rowOrigin - rowScale * low;
    if (minY >= bottom && prevMin >= bottom) continue;
    float width = ortho ? orthoWidth : denominator * invScale;
    float dx = cosy * width, dz = -siny * width;
    float x = pt.base[0] - cx * dx - depth * siny + dx * left;
    float z = pt.base[1] - cx * dz - depth * cosy + dz * left;
    float lastX = x + dx * (float)(PF_W - 1);
    float lastZ = z + dz * (float)(PF_W - 1);

    PfRowState rs;
    rs.fogStart = fogStart; rs.far = far; rs.perspective = perspective;
    rs.depth = depth; rs.pixelWidth = width;
    float bx0 = pfMin(x, lastX), bx1 = pfMax(x, lastX);
    float bz0 = pfMin(z, lastZ), bz1 = pfMax(z, lastZ);
    rs.castShadows = (bx0 <= pt.shadowBounds[2] && bx1 >= pt.shadowBounds[0] &&
                      bz0 <= pt.shadowBounds[3] && bz1 >= pt.shadowBounds[1] && pt.shadowCount > 0);
    if (depth > fogStart) {
      float f = sqrtf((depth - fogStart) * invFogRange);
      float v = roundf(f * 10.0f);
      if (v > 10.0f) v = 10.0f;
      if (v < 0.0f) v = 0.0f;
      rs.fog = v / 10.0f;
    } else rs.fog = 0.0f;

    float lastHeight = low;
    int groundTop = pfHeightPx(rowOrigin, rowScale, low);
    int groundWall = pfHeightPx(prevOrigin, prevScale, low);
    int lastIdx = -1, material = 0;
    for (int px = 0; px < PF_W; px++) {
      float posx = x, posz = z;
      x += dx; z += dz;
      int edge = pfCols[px];
      if (edge <= 0) continue;
      int gx = (int)posx, gy = (int)posz;   // positions are always positive here
      if (pt.rank > 0) {
        uint8_t cloud = pfWorldCloud(gx - pt.driftX, gy - pt.driftY);
        int thick = cloud & 15;
        if (thick > 0 && (cloud >> 4) < pt.rank) {
          int cTop = (int)(rowOrigin - rowScale * (PF_CLOUD_ALT + (float)(thick - 1)));
          if (cTop < pfColsAll[px] && cTop < PF_H) {
            pfCloudSlab(px, rowOrigin, rowScale, prevOrigin, prevScale, depth, thick, pfColsAll[px], pal, rs);
            pfColsAll[px] = (int16_t)cTop;
          }
        }
      }
      int idx = pfGroundIndex(gx, gy);
      if (idx != lastIdx) {                 // 16x16 world cell: reuse height/material for ~5 columns
        lastIdx = idx;
        float height = (float)pfLevels[idx];
        material = pfMats[idx];
        if (lastHeight != height) {
          lastHeight = height;
          groundTop = pfHeightPx(rowOrigin, rowScale, height);
          groundWall = pfHeightPx(prevOrigin, prevScale, height);
        }
      }
      int topY = groundTop, wallY = groundWall;
      if (topY >= edge && wallY >= edge) continue;

      // colors(position, height, index)
      float height = lastHeight;
      bool shaded = false;
      if (pt.rank > 0) {
        uint8_t c = pfWorldCloud(gx + pt.cloudSunX - pt.driftX, gy + pt.cloudSunY - pt.driftY);
        shaded = ((c & 15) > 1) && ((c >> 4) < pt.rank);
      }
      if (!shaded && rs.castShadows) {
        for (int si = 0; si < pt.shadowCount; si++) {
          float dxs = (float)gx - pt.shadows[si].center[0] + pal.sun[0] * height;
          float dys = (float)gy - pt.shadows[si].center[1] + pal.sun[1] * height;
          if (fabsf(dxs) < pt.reach && fabsf(dys) < pt.reach) {
            float a = (dxs * pt.shadows[si].cosv + dys * pt.shadows[si].sinv) / pt.shadows[si].span;
            float b = (dxs * pt.shadows[si].sinv - dys * pt.shadows[si].cosv) / PF_S_JET_SCALE;
            float fa = a + (pfJetPivotX() + 0.5f);
            int i = (int)fa; if ((float)i > fa) i--;
            float fk = pfJetPivotY() - b + 0.5f;
            int k = (int)fk; if ((float)k > fk) k--;
            if (i >= 0 && i < PF_JET_W && k >= 0 && k < PF_JET_L && PF_JET_SHADOW[k * PF_JET_W + i]) {
              shaded = true;
              break;
            }
          }
        }
      }
      uint16_t top = shaded ? pal.top_shade[material] : pal.top[material];
      uint16_t wall = shaded ? pal.wall_shade[material] : pal.wall[material];
      if (material < 4) {
        if (material == 3 && (uint8_t)(pfWorldNoiseAt(gx, gy) + (uint8_t)((int)pt.water[0] & 0xFF)) < 120) {
          top = shaded ? pal.top_shade[2] : pal.foam;
        } else if (!shaded && width < 1.8f) {
          uint8_t n = pfWorldNoiseAt((gx + (int)pt.water[1]) >> 2, gy);
          if (n > 243 && pfWorldNoiseAt((gx + 1024 - (int)pt.water[2]) >> 2, gy + 91) > 128)
            top = pal.spark[n > 252 ? 1 : 0];
        }
        wall = top;
      }
      uint16_t sTop = pfFogShade(top, pal, rs);
      uint16_t sWall = pfFogShade(wall, pal, rs);
      if (wallY < edge) { pfWriteSpan(px, wallY, edge, sWall, depth, false); edge = wallY; }
      if (topY < edge) { pfWriteSpan(px, topY, edge, sTop, depth, false); edge = topY; }
      pfCols[px] = (int16_t)edge;
      if (edge < pfColsAll[px]) pfColsAll[px] = (int16_t)edge;
      if (edge <= 0) openCols--;
    }
  }
}

static void pfDrawSky(const PfProjection &pr, const PfPalette &pal) {
  // perf: terrain columns are contiguous from pfCols[x] to bottom, so sky pixels are exactly
  // y < pfCols[x]. No z-buffer scan needed; per-row band/dither colours are computed once.
  bool perspective = pr.persp > 0.0f;
  float horizon = perspective ? (pr.center[1] - (pr.scale * pr.slope) / pr.persp) : -1.0e6f;
  int starOffset = 0;
  bool hasDisk = false;
  float diskX = 0, diskY = 0, diskR = 1.0f, diskR2 = 1.0f;
  if (0.0f < horizon && pfF.day != 0) {
    float focal = pr.scale / pr.persp;
    if (pfF.day == 2) starOffset = (int)(pr.yaw * focal);
    float len = sqrtf(pal.sun[0] * pal.sun[0] + pal.sun[1] * pal.sun[1]);
    float dx = -pal.sun[0] / len, dy = -pal.sun[1] / len;
    float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
    float along = -(dx * sn + dy * cs);
    if (along > 0.2f) {
      float size = pfF.day == 1 ? 0.05f : 0.022f;
      float elevation = pfF.day == 1 ? 0.12f : 0.3f;
      diskX = pr.center[0] + focal * (dx * cs - dy * sn) / along;
      diskY = horizon - focal * elevation / along;
      diskR = (float)PF_W * size;
      diskR2 = diskR * diskR;
      hasDisk = true;
    }
  }
  const float invSpan = 7.0f / ((float)PF_H * 0.75f);
  const bool night = (pfF.day == 2);
  for (int y = 0; y < PF_H; y++) {
    const bool skyRow = (float)y < horizon;
    int band = 0;
    float threshold = 0.0f;
    uint16_t c0 = pal.haze, c1 = pal.haze;
    if (skyRow) {
      float t = (horizon - (float)y) * invSpan;
      band = (int)t;
      threshold = (t - (float)band - 0.7f) * 54.4f;
      int b0 = band; if (b0 < 0) b0 = 0; else if (b0 > 7) b0 = 7;
      int b1 = band + 1; if (b1 < 0) b1 = 0; else if (b1 > 7) b1 = 7;
      c0 = pal.sky[b0]; c1 = pal.sky[b1];
    } else if (!perspective) {
      c0 = pal.top[0];
    }
    const int bayerRow = (y & 3) * 4;
    if (!night && !hasDisk) {
      // Daytime fast path: sky colour depends only on (x&3) dither phase per row.
      uint16_t dc[4];
      for (int k = 0; k < 4; k++)
        dc[k] = (skyRow && threshold > (float)PF_BAYER[bayerRow + k]) ? c1 : c0;
      uint16_t *row = pfFb + y * PF_W;
      for (int x = 0; x < PF_W; x++)
        if (pfCols[x] > y) row[x] = dc[x & 3];
      continue;
    }
    const int starY = y * 9973;
    const bool skyStars = skyRow && night && band > 1;
    uint16_t *row = pfFb + y * PF_W;
    for (int x = 0; x < PF_W; x++) {
      if (pfCols[x] <= y) continue;
      uint16_t color;
      if (skyRow) {
        float dither = (float)PF_BAYER[bayerRow + (x & 3)];
        color = (threshold > dither) ? c1 : c0;
        if (skyStars && pfHash8((uint32_t)(((x + starOffset) & 4095) * 73 + starY)) < 2)
          color = pal.sun_color;
        if (hasDisk) {
          float ddx = (float)x - diskX, ddy = (float)y - diskY;
          float dd2 = ddx * ddx + ddy * ddy;
          if (dd2 < diskR2) color = pal.sun_color;
          else if (dd2 < diskR2 * 3.61f) {
            float distance = sqrtf(dd2) / diskR;
            if ((1.9f - distance) * 14.0f > dither) color = pal.sun_glow;
          }
        }
      } else {
        color = c0;
      }
      row[x] = color;
    }
  }
}

static void pfDrawTrails(const PfProjection &pr, const PfPalette &pal) {
  float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
  int first = pr.jetAlpha < 0.5f ? 1 : 0;
  if (first > pfF.count) first = pfF.count;
  for (int ji = first; ji < pfF.count; ji++) {
    const PfJet &jet = pfF.jets[ji];
    float lifetime = 2.6f * (0.3f + 0.7f * jet.load);
    for (int wing = 0; wing < 2; wing++) {
      bool hasLast = false;
      PfProjPoint last;
      for (int n = 0; n < jet.trailLen; n++) {
        const PfTrailPoint &tp = jet.trail[wing][(jet.trailHead + PF_TRAIL_CAPACITY - 1 - n) % PF_TRAIL_CAPACITY];
        float age = (pfF.time - tp.born) / lifetime;
        if (age >= 1.0f) break;
        PfProjPoint next;
        if (!pfProjectWithYaw(pr, tp.p, sn, cs, &next)) { hasLast = false; continue; }
        if (!hasLast) { last = next; hasLast = true; continue; }
        float dx = next.x - last.x, dy = next.y - last.y;
        float span = pfMax(fabsf(dx), fabsf(dy));
        if (span >= 600.0f) { last = next; continue; }
        int width = next.m > 2.4f ? 2 : 1;
        int pxi = (int)floorf(pfMax(last.x, next.x) + 0.5f) + width;
        int pxn = (int)floorf(pfMin(last.x, next.x) + 0.5f);
        int pyi = (int)floorf(pfMax(last.y, next.y) + 0.5f) + width;
        int pyn = (int)floorf(pfMin(last.y, next.y) + 0.5f);
        if (pxi <= 0 || pxn >= PF_W || pyi <= 0 || pyn >= PF_H) { last = next; continue; }
        int steps = (int)span + 1;
        if (steps < 1) steps = 1;
        float alpha = age < 0.5f ? 1.0f : (1.0f - age) * 2.0f;
        uint16_t color = pal.trails[age < 0.25f ? 0 : (age < 0.6f ? 1 : 2)];
        const int16_t zlim = pfZq(next.depth - 1.0f);
        const float invSteps = 1.0f / (float)(steps > 1 ? steps - 1 : 1);
        for (int k = 0; k < steps; k++) {
          float fk = (float)k * invSteps;
          int x = (int)(last.x + dx * fk + 0.5f);
          int y = (int)(last.y + dy * fk + 0.5f);
          for (int yy = y; yy < y + width; yy++) {
            for (int xx = x; xx < x + width; xx++) {
              if (xx < 0 || xx >= PF_W || yy < 0 || yy >= PF_H) continue;
              int at = yy * PF_W + xx;
              if (pfZ[at] >= zlim &&
                  alpha * 16.0f > (float)PF_BAYER[(yy & 3) * 4 + (xx & 3)])
                pfFb[at] = color;
            }
          }
        }
        last = next;
      }
    }
  }
}

static void pfDrawSmoke(const PfProjection &pr, const PfPalette &pal) {
  float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
  for (int i = 0; i < PF_SMOKE_CAPACITY; i++) {
    const PfSmoke &sm = pfF.smoke[i];
    if (sm.life <= 0.0f) continue;
    float age = pfF.time - sm.born;
    if (age < 0.0f || age >= sm.life) continue;
    float t = age / sm.life;
    float push = (1.0f - expf(-age * 5.0f)) / 5.0f;
    float point[3] = {sm.pos[0] + sm.push[0] * push, sm.pos[1] + sm.push[1] * push, sm.pos[2] + age * 2.5f};
    PfProjPoint pp;
    if (!pfProjectWithYaw(pr, point, sn, cs, &pp)) continue;
    float radius = pfMax(sm.size * (1.0f + 2.4f * t) * pp.m, 0.8f);
    if (radius > 60.0f) continue;
    float invR2 = pfRecip(radius * radius);
    float fade = 1.0f - t;
    float alpha = sm.strength * fade * fade * (t < 0.08f ? t / 0.08f : 1.0f) *
                  (pfF.day == 2 ? 0.55f : 1.0f);
    float shade = 26.0f + 70.0f * t;
    uint16_t color = pfRgb565((int)shade, (int)(shade + 1.0f), (int)(shade + 7.0f));
    const int16_t zlim = pfZq(pp.depth - 1.0f);
    int y0 = (int)(pp.y - radius), y1 = (int)(pp.y + radius) + 1;
    int x0 = (int)(pp.x - radius), x1 = (int)(pp.x + radius) + 1;
    if (y0 < 0) y0 = 0; if (y1 > PF_H - 1) y1 = PF_H - 1;
    if (x0 < 0) x0 = 0; if (x1 > PF_W - 1) x1 = PF_W - 1;
    for (int y = y0; y <= y1; y++) {
      for (int x = x0; x <= x1; x++) {
        float dx = (float)x - pp.x, dy = (float)y - pp.y;
        float d = (dx * dx + dy * dy) * invR2;
        int at = y * PF_W + x;
        if (d <= 1.0f && pfZ[at] >= zlim) {
          float a = pfClamp(alpha * (1.0f - d * 0.7f), 0.0f, 1.0f);
          pfFb[at] = pfBlend565(pfFb[at], color, a);
        }
      }
    }
  }
}

// ---- aircraft voxel splat ----
static void pfAircraftLights(const float axes[3][3], const PfPalette &pal, int out[2]) {
  for (int k = 0; k < 2; k++) {
    float side = (k == 0) ? -1.0f : 1.0f;
    float n[3];
    for (int i = 0; i < 3; i++) n[i] = axes[2][i] + side * 0.4f * axes[0][i];
    float dot = -n[0] * pal.sun[0] - n[1] * pal.sun[1] + n[2] * 1.1f;
    float norm = sqrtf((pal.sun[0] * pal.sun[0] + pal.sun[1] * pal.sun[1] + 1.21f) *
                       (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]));
    float value = dot / pfMax(norm, 1e-6f);
    float lo = pfF.day == 2 ? 0.4f : 0.66f;
    float hi = pfF.day == 2 ? 0.74f : 0.9f;
    out[k] = value > hi ? 1 : (value < lo ? 2 : 0);
  }
}

static bool pfCovAny = false;
static int pfCovMinX = 0, pfCovMinY = 0, pfCovMaxX = -1, pfCovMaxY = -1;

static void pfDrawJetVoxels(const PfProjection &pr, const PfPalette &pal, int slot,
                            int &bx0, int &by0, int &bx1, int &by1) {
  const PfJet &jet = pfF.jets[slot];
  float opacity = (slot == 0) ? pfClamp(pr.jetAlpha, 0.0f, 1.0f) : 1.0f;
  if (opacity <= 0.01f) return;
  float axes[3][3];
  pfJetAxes(jet, axes);
  int lights[2];
  pfAircraftLights(axes, pal, lights);
  float sn = sinf(pr.yaw), cs = cosf(pr.yaw);

  float cx = jet.pos[0] - pr.pos[0], cy = jet.pos[1] - pr.pos[1], cz = jet.pos[2] - pr.pos[2];
  float r0 = cx * cs - cy * sn;
  float d0 = -(cx * sn + cy * cs);
  if (1.0f + pr.persp * d0 < 0.12f) return;
  float depthRadius = (float)PF_JET_L * 0.6f * PF_S_JET_SCALE;
  float denom = pfMax(1.0f + pr.persp * d0 - pr.persp * depthRadius, 0.2f);
  float big = PF_S_JET_SCALE * pr.scale / denom;
  // perf: choose sprite model / subsampling by physical size (reference resolution 128 logical)
  const float bigPhys = big * 128.0f / (float)PF_W;
  bool coarse = (bigPhys <= 1.5f);
  const PfVoxel *vox = coarse ? PF_JET_COARSE : PF_JET_FINE;
  int count = coarse ? PF_JET_COARSE_COUNT : PF_JET_FINE_COUNT;
  float step = coarse ? 2.0f : 1.0f;
  float cc = (step - 1.0f) * 0.5f;
  float split = ceilf(pfJetPivotX() - (step - 1.0f) * 0.5f);
  int samples;
  if (bigPhys < 0.3f) samples = 1;
  else {
    samples = (int)ceilf(2.0f * bigPhys - 0.24f);
    if (samples < 2) samples = 2;
    if (samples > 3) samples = 3;
  }
  float sampleOff[4];
  for (int i = 0; i < samples; i++)
    sampleOff[i] = (((float)i + 0.5f) / (float)samples - 0.5f) * step;

  float pivotX = pfJetPivotX(), pivotY = pfJetPivotY(), pivotZ = pfJetPivotZ();
  float spread = pfF.spread;
  // Transform the three local aircraft axes into camera space once.
  float camR[3], camD[3], camU[3];
  for (int k = 0; k < 3; k++) {
    float sc = PF_S_JET_SCALE * ((k == 2) ? spread : 1.0f);
    float ax = axes[k][0] * sc, ay = axes[k][1] * sc, az = axes[k][2] * sc;
    camR[k] = ax * cs - ay * sn;
    camD[k] = -(ax * sn + ay * cs);
    camU[k] = az;
  }
  for (int vi = 0; vi < count; vi++) {
    const PfVoxel &v = vox[vi];
    int bank = ((float)v.x >= split) ? 1 : 0;
    int ci = v.color;
    if (ci > 64) ci = 64;
    uint16_t color = PF_JET_PAL[pfF.day][lights[bank]][ci];
    float lu0 = (float)v.layer - pivotZ;
    for (int ay = 0; ay < samples; ay++) {
      float lfy = pivotY - ((float)v.y + cc + sampleOff[ay]);
      float brBase = r0 + lfy * camR[1] + lu0 * camR[2];
      float bdBase = d0 + lfy * camD[1] + lu0 * camD[2];
      float buBase = cz + lfy * camU[1] + lu0 * camU[2];
      for (int ax = 0; ax < samples; ax++) {
        float lrx = (float)v.x + cc + sampleOff[ax] - pivotX;
        float right = brBase + lrx * camR[0];
        float depth = bdBase + lrx * camD[0];
        float den = 1.0f + pr.persp * depth;
        if (den < 0.12f) continue;
        float up = buBase + lrx * camU[0];
        float m = pr.scale * pfRecip(den);
        float fpx = pr.center[0] + m * right + 0.5f;
        float fpy = pr.center[1] - m * (up + pr.slope * depth) + 0.5f;
        int x = (int)fpx; if ((float)x > fpx) x--;
        int y = (int)fpy; if ((float)y > fpy) y--;
        if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) continue;
        int at = y * PF_W + x;
        int16_t d = pfZq(depth - 1.0f);
        if (d >= pfZ[at]) continue;
        pfZ[at] = d;
        pfFb[at] = (opacity >= 0.99f) ? color : pfBlend565(pfFb[at], color, opacity);
        pfCov[at] = 1;
        if (x < bx0) bx0 = x;
        if (x > bx1) bx1 = x;
        if (y < by0) by0 = y;
        if (y > by1) by1 = y;
      }
    }
  }
}

static inline void pfFlamePx(int x, int y, uint16_t c, int16_t zq) {
  if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) return;
  const float dx = (float)x - PF_CX, dy = (float)y - PF_CY;
  if (dx * dx + dy * dy > PF_SAFE_R * PF_SAFE_R) return;
  const int at = y * PF_W + x;
  // Depth-test against terrain / aircraft / mountains so exhaust cannot show
  // through geometry in front of it (same convention as tracers/smoke).
  if (pfZ[at] < zq) return;
  pfFb[at] = c;
}
// 机体尾焰（屏幕空间双层线，逐像素与场景深度比较：被地形/机体挡住的尾焰不显示，
// 位于机体后方的部分不会穿透前景；外焰橙红 2px + 内核黄白/加力青白 1px，随机抖动长度）。
static void pfDrawExhaust(const PfProjection &pr, const PfPalette &pal) {
  (void)pal;
  const uint16_t cOuter = pfRgb565(255, 106, 26);
  const uint16_t cMid = pfRgb565(255, 188, 70);
  const uint16_t cCore = pfRgb565(255, 246, 204);
  const uint16_t cBoost = pfRgb565(170, 234, 255);
  const float baseLen = pfFlameLength();
  if (baseLen <= 0.2f) return;
  const float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
  for (int ji = 0; ji < pfF.count; ji++) {
    const PfJet &j = pfF.jets[ji];
    float len = baseLen * (ji == 0 ? 1.45f : 0.95f);   // 可见尾焰长度（约 16 局部单位，加力时随 baseLen 拉长）
    if (ji > 0) len *= 0.85f + 0.4f * pfClamp(j.load, 0.0f, 1.0f);
    len *= 0.84f + 0.16f * (float)(pfHash8((uint32_t)(ji * 37 + (int)(pfF.time * 34.0f))) & 255) / 255.0f;
    if (len < 1.0f) continue;
    const float bend = pfFlameBend() * len * 0.38f * (ji == 0 ? 1.0f : 0.6f);
    float axes[3][3];
    pfJetAxes(j, axes);
    for (int side = -1; side <= 1; side += 2) {
      float noz[3];
      pfJetNozzle((float)side, noz);
      const float sx = (float)(side * 2 - 1);
      float locals[3][3] = {
        {noz[0], noz[1], noz[2]},                                  // nozzle
        {noz[0] + bend * 0.6f + sx * 0.25f, noz[1] - len, noz[2]}, // tip
        {noz[0] + bend * 0.22f, noz[1] - len * 0.48f, noz[2]},     // core tip
      };
      float pts[3][3];
      for (int q = 0; q < 3; q++) {
        for (int k = 0; k < 3; k++)
          pts[q][k] = j.pos[k] + PF_S_JET_SCALE * (locals[q][0] * axes[0][k] + locals[q][1] * axes[1][k] + locals[q][2] * axes[2][k]);
      }
      PfProjPoint pNoz, pTip, pCore;
      if (!pfProjectWithYaw(pr, pts[0], sn, cs, &pNoz)) continue;
      if (!pfProjectWithYaw(pr, pts[1], sn, cs, &pTip)) continue;
      if (!pfProjectWithYaw(pr, pts[2], sn, cs, &pCore)) continue;
      const int nx = (int)floorf(pNoz.x + 0.5f), ny = (int)floorf(pNoz.y + 0.5f);
      const int tx = (int)floorf(pTip.x + 0.5f), ty = (int)floorf(pTip.y + 0.5f);
      const int cx = (int)floorf(pCore.x + 0.5f), cy = (int)floorf(pCore.y + 0.5f);
      auto line = [&](int x0, int y0, int x1, int y1, float d0, float d1, uint16_t col, bool thick) {
        int ddx = x1 - x0, ddy = y1 - y0;
        if (ddx < 0) ddx = -ddx;
        if (ddy < 0) ddy = -ddy;
        int steps = ddx > ddy ? ddx : ddy;
        if (steps > 160) steps = 160;
        for (int i = 0; i <= steps; i++) {
          const float t = (steps > 0) ? (float)i / (float)steps : 1.0f;
          const int x = x0 + (int)floorf((float)(x1 - x0) * t + 0.5f);
          const int y = y0 + (int)floorf((float)(y1 - y0) * t + 0.5f);
          const int16_t zq = pfZq(d0 + (d1 - d0) * t - 1.0f);
          pfFlamePx(x, y, col, zq);
          if (thick) pfFlamePx(x + 1, y, col, zq);
        }
      };
      line(nx, ny, tx, ty, pNoz.depth, pTip.depth, cOuter, true);
      const bool hot = (ji == 0 && pfF.boost > 0.35f);
      line(nx, ny, cx, cy, pNoz.depth, pCore.depth, cMid, false);
      const int16_t nzq = pfZq(pNoz.depth - 1.0f);
      pfFlamePx(nx, ny, hot ? cBoost : cCore, nzq);
      pfFlamePx(nx + 1, ny, hot ? cBoost : cCore, nzq);
    }
  }
}

static void pfDrawJets(const PfProjection &pr, const PfPalette &pal) {
  // Clear only the previous jets' bounding box (avoids 16KB memset + full-screen outline scan).
  if (pfCovAny) {
    for (int y = pfCovMinY; y <= pfCovMaxY; y++)
      memset(pfCov + y * PF_W + pfCovMinX, 0, (size_t)(pfCovMaxX - pfCovMinX + 1));
    pfCovAny = false;
  }
  int bx0 = PF_W, by0 = PF_H, bx1 = -1, by1 = -1;
  for (int i = pfF.count - 1; i >= 0; i--) pfDrawJetVoxels(pr, pal, i, bx0, by0, bx1, by1);
  if (bx1 < bx0 || by1 < by0) return;
  int ox0 = bx0 - 1; if (ox0 < 0) ox0 = 0;
  int oy0 = by0 - 1; if (oy0 < 0) oy0 = 0;
  int ox1 = bx1 + 1; if (ox1 >= PF_W) ox1 = PF_W - 1;
  int oy1 = by1 + 1; if (oy1 >= PF_H) oy1 = PF_H - 1;
  pfCovMinX = ox0; pfCovMaxX = ox1; pfCovMinY = oy0; pfCovMaxY = oy1; pfCovAny = true;
  uint16_t outline = pal.outline;
  for (int y = oy0; y <= oy1; y++) {
    for (int x = ox0; x <= ox1; x++) {
      int at = y * PF_W + x;
      if (pfCov[at] != 0) continue;
      int nb[4]; int n = 0;
      if (x > 0 && pfCov[at - 1] == 1) nb[n++] = at - 1;
      if (x < PF_W - 1 && pfCov[at + 1] == 1) nb[n++] = at + 1;
      if (y > 0 && pfCov[at - PF_W] == 1) nb[n++] = at - PF_W;
      if (y < PF_H - 1 && pfCov[at + PF_W] == 1) nb[n++] = at + PF_W;
      if (n == 0) continue;
      int16_t best = pfZ[nb[0]];
      for (int k = 1; k < n; k++) if (pfZ[nb[k]] < best) best = pfZ[nb[k]];
      if (pfZ[at] > best) {
        pfFb[at] = outline;
        pfZ[at] = best;
        pfCov[at] = 2;
      }
    }
  }
}

// ---------------------------------------------------------------------------
// 程序化敌机体素 / 敌机渲染 / 弹道粒子 / 金色引导点
// ---------------------------------------------------------------------------
static PfVoxel pfFoeVox[PF_FOE_VOX_MAX];
static int pfFoeVoxCount = 0;
static uint16_t pfFoePal[3][3][8];   // [day][light 0/1/2][color index 1..7]
static uint16_t pfFoeAcePal[3][3][8]; // 王牌金涂装

static void pfFoeAdd(int x, int y, int z, int ci) {
  if (pfFoeVoxCount >= PF_FOE_VOX_MAX) return;
  PfVoxel &v = pfFoeVox[pfFoeVoxCount++];
  v.x = (uint8_t)(x + 16);
  v.y = (uint8_t)(y + 16);
  v.layer = (uint8_t)z;
  v.color = (uint8_t)ci;
}

static void pfBuildFoeModel() {
  pfFoeVoxCount = 0;
  // 1) fuselage: y -12..14 (step 2), width 3/5 cells, 3 layers (z=1..3)
  for (int y = -12; y <= 14; y += 2) {
    int xr = (y >= 10 || y <= -12) ? 2 : 4;
    if (y == 14) xr = 0;
    for (int x = -xr; x <= xr; x += 2) {
      for (int z = 1; z <= 3; z++) {
        uint8_t ci = (z == 3) ? 2 : (z == 1 ? 3 : 1);
        pfFoeAdd(x, y, z, ci);
      }
    }
  }
  // 2) delta wings at z=2
  for (int y = -8; y <= 2; y += 2) {
    int span = 10 - ((y + 8) / 2);     // 10,9,8,7,6,5 -> rounded to even
    span &= ~1;
    if (span < 4) span = 4;
    for (int s = -1; s <= 1; s += 2) {
      for (int x = 6; x <= span; x += 2) {
        pfFoeAdd(s * x, y, 2, (x >= span) ? 2 : 1);
      }
    }
  }
  // 3) tail fins (z=3,4)
  for (int y = -12; y <= -8; y += 2) {
    for (int s = -1; s <= 1; s += 2) {
      pfFoeAdd(s * 4, y, 3, 3);
      pfFoeAdd(s * 4, y, 4, 2);
    }
  }
  // 4) cockpit glass (z=4) + spine
  pfFoeAdd(0, 2, 4, 4);
  pfFoeAdd(0, 4, 4, 4);
  pfFoeAdd(0, -2, 4, 2);
  pfFoeAdd(0, -4, 4, 2);
  // 5) twin engine glow at rear (y=-14)
  for (int s = -1; s <= 1; s += 2) {
    pfFoeAdd(s * 2, -14, 1, 5);
    pfFoeAdd(s * 2, -14, 2, 6);
  }
  // palette: red enemy livery for 3 times of day × 3 light levels
  static const uint8_t base[3][8][3] = {
    { {0,0,0}, {176,32,24}, {236,92,52}, {104,16,16}, {18,30,42}, {255,144,32}, {255,236,128}, {255,255,255} },
    { {0,0,0}, {198,56,34}, {255,116,60}, {120,26,20}, {24,20,30}, {255,168,52}, {255,242,150}, {255,255,255} },
    { {0,0,0}, {128,22,20}, {196,56,38}, {72,12,14}, {10,12,22}, {255,120,24}, {255,214,96}, {255,255,255} },
  };
  static const float lightK[3] = {1.0f, 1.18f, 0.74f};
  for (int d = 0; d < 3; d++) {
    for (int l = 0; l < 3; l++) {
      for (int ci = 0; ci < 8; ci++) {
        float k = lightK[l];
        int r = (int)(base[d][ci][0] * k), g = (int)(base[d][ci][1] * k), b = (int)(base[d][ci][2] * k);
        pfFoePal[d][l][ci] = pfRgb565(r, g, b);
      }
    }
  }
  // 王牌金/琥珀涂装（深蓝座舱 + 金色机身 + 橙色尾焰）
  static const uint8_t aceBase[3][8][3] = {
    { {0,0,0}, {212,144,36}, {255,214,96}, {120,72,20}, {18,30,46}, {255,132,32}, {255,242,150}, {255,255,255} },
    { {0,0,0}, {228,164,52}, {255,226,120}, {140,84,26}, {22,22,36}, {255,156,52}, {255,246,170}, {255,255,255} },
    { {0,0,0}, {150,100,28}, {216,164,66}, {84,52,16}, {10,14,26}, {255,120,24}, {255,220,110}, {255,255,255} },
  };
  for (int d = 0; d < 3; d++) {
    for (int l = 0; l < 3; l++) {
      for (int ci = 0; ci < 8; ci++) {
        float k = lightK[l];
        int r = (int)(aceBase[d][ci][0] * k), g = (int)(aceBase[d][ci][1] * k), b = (int)(aceBase[d][ci][2] * k);
        pfFoeAcePal[d][l][ci] = pfRgb565(r, g, b);
      }
    }
  }
}

static inline void pfSplatFoePoint(const PfProjection &pr, float r0, float d0, float cz,
                                   const float camR[3], const float camD[3], const float camU[3],
                                   float lrx, float lfy, float lu, uint16_t color) {
  const float right = r0 + lrx * camR[0] + lfy * camR[1] + lu * camR[2];
  const float depth = d0 + lrx * camD[0] + lfy * camD[1] + lu * camD[2];
  const float den = 1.0f + pr.persp * depth;
  if (den < 0.12f) return;
  const float up = cz + lrx * camU[0] + lfy * camU[1] + lu * camU[2];
  const float m = pr.scale * pfRecip(den);
  const float fpx = pr.center[0] + m * right + 0.5f;
  const float fpy = pr.center[1] - m * (up + pr.slope * depth) + 0.5f;
  int x = (int)fpx; if ((float)x > fpx) x--;
  int y = (int)fpy; if ((float)y > fpy) y--;
  if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) return;
  const int at = y * PF_W + x;
  const int16_t zq = pfZq(depth - 1.0f);
  if (zq >= pfZ[at]) return;
  pfZ[at] = zq;
  pfFb[at] = color;
}

static void pfDrawFoes(const PfProjection &pr, const PfPalette &pal) {
  const float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
  for (int fi = 0; fi < PF_FOE_MAX; fi++) {
    const PfFoe &f = pfF.foes[fi];
    if (!f.alive) continue;
    float axes[3][3];
    pfJetSpinAxes(f.yaw, f.pitch, f.roll, axes);
    int lights[2];
    pfAircraftLights(axes, pal, lights);
    const float cx = f.pos[0] - pr.pos[0], cy = f.pos[1] - pr.pos[1], cz = f.pos[2] - pr.pos[2];
    const float r0 = cx * cs - cy * sn;
    const float d0 = -(cx * sn + cy * cs);
    if (1.0f + pr.persp * d0 < 0.12f) continue;
    const float denom = pfMax(1.0f + pr.persp * d0 - pr.persp * (12.0f * PF_FOE_SCALE), 0.2f);
    const float big = PF_FOE_SCALE * pr.scale / denom;
    const int samples = (big < 0.32f) ? 1 : 2;
    float camR[3], camD[3], camU[3];
    for (int k = 0; k < 3; k++) {
      const float sc = PF_FOE_SCALE;
      const float ax = axes[k][0] * sc, ay = axes[k][1] * sc, az = axes[k][2] * sc;
      camR[k] = ax * cs - ay * sn;
      camD[k] = -(ax * sn + ay * cs);
      camU[k] = az;
    }
    for (int vi = 0; vi < pfFoeVoxCount; vi++) {
      const PfVoxel &v = pfFoeVox[vi];
      const int bank = ((int)v.x >= 16) ? 1 : 0;
      const uint16_t color = (f.kind == 1)
          ? pfFoeAcePal[pfF.day][lights[bank]][v.color & 7]
          : pfFoePal[pfF.day][lights[bank]][v.color & 7];
      const float lrx = (float)((int)v.x - 16);
      const float lfy = (float)((int)v.y - 16);
      const float lu = (float)((int)v.layer - 2);
      if (samples == 1) {
        pfSplatFoePoint(pr, r0, d0, cz, camR, camD, camU, lrx, lfy, lu, color);
      } else {
        pfSplatFoePoint(pr, r0, d0, cz, camR, camD, camU, lrx - 0.55f, lfy - 0.55f, lu, color);
        pfSplatFoePoint(pr, r0, d0, cz, camR, camD, camU, lrx + 0.55f, lfy - 0.55f, lu, color);
        pfSplatFoePoint(pr, r0, d0, cz, camR, camD, camU, lrx - 0.55f, lfy + 0.55f, lu, color);
        pfSplatFoePoint(pr, r0, d0, cz, camR, camD, camU, lrx + 0.55f, lfy + 0.55f, lu, color);
      }
    }
  }
}

static inline void pfDrawPxNoZ(int x, int y, uint16_t color) {
  if (x >= 0 && x < PF_W && y >= 0 && y < PF_H) pfFb[y * PF_W + x] = color;
}
    // Line tracer: short tail segment + bright tip.
// 逐像素深度测试（不再穿地形/悬空），末段 0.2s Bayer 渐隐，粗弹对近距离 2px。
static inline void pfTracerPut(int x, int y, int16_t zq, int k, uint16_t col) {
  if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) return;
  const int at = y * PF_W + x;
  if (pfZ[at] <= zq) return;
  if (k < 256 && (k >> 4) <= (int)PF_BAYER[(y & 3) * 4 + (x & 3)]) return;
  pfFb[at] = col;
}
static void pfDrawTracerWorld(const PfProjection &pr, const float tail[3], const float head[3],
                              uint16_t lineCol, uint16_t headCol, int thick, int k) {
  if (k <= 0) return;
  const float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
  PfProjPoint p0, p1;
  if (!pfProjectWithYaw(pr, tail, sn, cs, &p0)) return;
  if (!pfProjectWithYaw(pr, head, sn, cs, &p1)) return;
  if ((p0.x < -8.0f && p1.x < -8.0f) || (p0.x > (float)PF_W + 8.0f && p1.x > (float)PF_W + 8.0f) ||
      (p0.y < -8.0f && p1.y < -8.0f) || (p0.y > (float)PF_H + 8.0f && p1.y > (float)PF_H + 8.0f)) return;
  const int x0 = (int)floorf(p0.x + 0.5f), y0 = (int)floorf(p0.y + 0.5f);
  const int x1 = (int)floorf(p1.x + 0.5f), y1 = (int)floorf(p1.y + 0.5f);
  int ddx = x1 - x0, ddy = y1 - y0;
  if (ddx < 0) ddx = -ddx;
  if (ddy < 0) ddy = -ddy;
  int steps = ddx > ddy ? ddx : ddy;
  if (steps > 240) steps = 240;
  for (int i = 0; i <= steps; i++) {
    const float t = (steps > 0) ? (float)i / (float)steps : 1.0f;
    const int x = x0 + (int)floorf((float)(x1 - x0) * t + 0.5f);
    const int y = y0 + (int)floorf((float)(y1 - y0) * t + 0.5f);
    const float depth = p0.depth + (p1.depth - p0.depth) * t;
    const int16_t zq = pfZq(depth - 1.0f);
    for (int ox = 0; ox < thick; ox++) pfTracerPut(x + ox, y, zq, k, lineCol);
  }
  const int16_t zq1 = pfZq(p1.depth - 1.0f);
  pfTracerPut(x1, y1, zq1, 256, headCol);
}
static void pfDrawProjectiles(const PfProjection &pr, const PfPalette &pal) {
  (void)pal;
  const float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
  // explosions: expanding rings
  for (int i = 0; i < PF_BOOM_MAX; i++) {
    const PfBoom &b = pfF.booms[i];
    if (!b.alive) continue;
    float t = b.age / b.dur;
    if (t < 0.0f || t >= 1.0f) continue;
    PfProjPoint pp;
    float p[3] = {b.pos[0], b.pos[1], b.pos[2]};
    if (!pfProjectWithYaw(pr, p, sn, cs, &pp)) continue;
    const float rad = b.size * (0.3f + 1.25f * t);
    const int rr = (int)(rad + 0.5f);
    const int cx = (int)(pp.x + 0.5f), cy = (int)(pp.y + 0.5f);
    if (cx < -rr || cx >= PF_W + rr || cy < -rr || cy >= PF_H + rr) continue;
    const int16_t zq = pfZq(pp.depth - 1.0f);
    const uint16_t col = (t < 0.45f) ? b.color : ((t < 0.8f) ? 0xFB60 : 0x8C71);
    for (int k = 0; k < 10; k++) {
      float a = (float)k * 0.6283f + t * 2.0f;
      int x = cx + (int)(cosf(a) * rad), y = cy + (int)(sinf(a) * rad);
      if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) continue;
      int at = y * PF_W + x;
      if (pfZ[at] > zq) pfFb[at] = col;
    }
  }
  const uint16_t cFire1 = pfRgb565(255, 214, 96), cFire0 = pfRgb565(255, 250, 224);
  const uint16_t cFoe1 = pfRgb565(255, 104, 84), cFoe0 = pfRgb565(255, 226, 214);
  // 玩家/敌机子弹 —— 线状 tracer（tail = 速度 * min(age, 0.04s)）
  for (int i = 0; i < PF_PB_MAX; i++) {
    const PfBullet &b = pfF.pb[i];
    if (!b.alive) continue;
    const float age = b.life0 - b.life;
    if (age < 0.0f) continue;
    const float tailT = age < PF_TRACER_TAIL ? age : PF_TRACER_TAIL;
    float tail[3] = {b.pos[0] - b.vel[0] * tailT, b.pos[1] - b.vel[1] * tailT, b.pos[2] - b.vel[2] * tailT};
    const float head[3] = {b.pos[0], b.pos[1], b.pos[2]};
    const int k = (age > b.life0 - 0.2f) ? (int)(256.0f * (b.life0 - age) / 0.2f) : 256;
    PfProjPoint ph;
    int thick = 1;
    if (pfProjectWithYaw(pr, head, sn, cs, &ph) && ph.m > 0.75f) thick = 2;
    pfDrawTracerWorld(pr, tail, head, cFire1, cFire0, thick, k < 0 ? 0 : (k > 256 ? 256 : k));
  }
  for (int i = 0; i < PF_EB_MAX; i++) {
    const PfBullet &b = pfF.eb[i];
    if (!b.alive) continue;
    const float age = b.life0 - b.life;
    if (age < 0.0f) continue;
    const float tailT = age < PF_TRACER_TAIL ? age : PF_TRACER_TAIL;
    float tail[3] = {b.pos[0] - b.vel[0] * tailT, b.pos[1] - b.vel[1] * tailT, b.pos[2] - b.vel[2] * tailT};
    const float head[3] = {b.pos[0], b.pos[1], b.pos[2]};
    const int k = (age > b.life0 - 0.2f) ? (int)(256.0f * (b.life0 - age) / 0.2f) : 256;
    pfDrawTracerWorld(pr, tail, head, cFoe1, cFoe0, 2, k < 0 ? 0 : (k > 256 ? 256 : k));
  }
  // missiles: orange streak + white-hot head
  for (int i = 0; i < PF_MSL_MAX; i++) {
    const PfMissile &m = pfF.ms[i];
    if (!m.alive) continue;
    float tail[3] = {m.pos[0] - m.dir[0] * 14.0f, m.pos[1] - m.dir[1] * 14.0f, m.pos[2] - m.dir[2] * 14.0f};
    const float head[3] = {m.pos[0], m.pos[1], m.pos[2]};
    pfDrawTracerWorld(pr, tail, head, pfRgb565(250, 140, 40), cFire0, 2, 256);
  }
  // 敌机追踪导弹：红/洋红尾迹 + 白热弹头（与玩家橙色导弹区分）
  for (int i = 0; i < PF_EMSL_MAX; i++) {
    const PfEMissile &m = pfF.emsl[i];
    if (!m.alive) continue;
    float tail[3] = {m.pos[0] - m.dir[0] * 16.0f, m.pos[1] - m.dir[1] * 16.0f, m.pos[2] - m.dir[2] * 16.0f};
    const float head[3] = {m.pos[0], m.pos[1], m.pos[2]};
    pfDrawTracerWorld(pr, tail, head, pfRgb565(255, 70, 96), pfRgb565(255, 238, 214), 2, 256);
    // 弹头闪烁红晕（每 4 帧 1px 亮点）
    PfProjPoint hp;
    if (pfProjectWithYaw(pr, head, sn, cs, &hp) && (((int)(pfF.time * 20.0f)) & 1)) {
      const int hx = (int)floorf(hp.x + 0.5f), hy = (int)floorf(hp.y + 0.5f);
      for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
        const int d2 = dx * dx + dy * dy;
        if (d2 < 1 || d2 > 5) continue;
        const int x = hx + dx, y = hy + dy;
        if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) continue;
        const int at = y * PF_W + x;
        if (pfZ[at] > pfZq(hp.depth - 1.0f)) pfFb[at] = pfRgb565(255, 64, 56);
      }
    }
  }
  // 补给掉落物：修复=绿色十字 / 补弹=琥珀菱形（脉动 + 黑描边 + 深度测试）
  for (int i = 0; i < PF_DROP_MAX; i++) {
    const PfDrop &d = pfF.drops[i];
    if (!d.alive) continue;
    PfProjPoint pp;
    float p[3] = {d.pos[0], d.pos[1], d.pos[2]};
    if (!pfProjectWithYaw(pr, p, sn, cs, &pp)) continue;
    const float pulse = 0.5f + 0.5f * sinf(pfF.time * 9.0f);
    const int rad = (pp.m > 1.3f ? 3 : 2) + (pulse > 0.78f ? 1 : 0);
    const int cx = (int)(pp.x + 0.5f), cy = (int)(pp.y + 0.5f);
    const int16_t zq = pfZq(pp.depth - 1.5f);
    const uint16_t cIn = (d.kind == 0) ? pfRgb565(88, 255, 132) : pfRgb565(255, 208, 70);
    const uint16_t cHi = (d.kind == 0) ? 0xFFFF : pfRgb565(255, 248, 196);
    for (int dy = -rad - 1; dy <= rad + 1; dy++) {
      for (int dx = -rad - 1; dx <= rad + 1; dx++) {
        const int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
        bool ink, hi = false;
        if (d.kind == 0) {
          ink = (adx <= 1 && ady <= rad) || (ady <= 1 && adx <= rad);
          hi = (adx <= 1 && ady <= 1);
        } else {
          ink = (adx + ady <= rad);
          hi = (adx + ady <= rad - 2) && pulse > 0.40f;
        }
        const bool ring = !ink && ((d.kind == 0) ? (adx + ady <= rad + 1) : (adx + ady <= rad + 1));
        if (!ink && !ring) continue;
        const int x = cx + dx, y = cy + dy;
        if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) continue;
        const int at = y * PF_W + x;
        if (pfZ[at] <= zq) continue;
        pfFb[at] = ink ? (hi ? cHi : cIn) : 0x0000;
      }
    }
  }
}

// ---- ：180x180 布局辅助（中心 89.5,89.5，圆屏安全半径 90，2x2 → 360x360）----
static inline bool pfInRoundRect(int x, int y, int x0, int y0, int x1, int y1, int r) {
  if (x < x0 || x > x1 || y < y0 || y > y1) return false;
  if (r <= 0) return true;
  const int cx = (x < x0 + r) ? (x0 + r) : ((x > x1 - r) ? (x1 - r) : x);
  const int cy = (y < y0 + r) ? (y0 + r) : ((y > y1 - r) ? (y1 - r) : y);
  const int dx = x - cx, dy = y - cy;
  return dx * dx + dy * dy <= r * r;
}
static inline bool pfInPanelCircle(int x, int y) {
  const float dx = (float)x - PF_CX, dy = (float)y - PF_CY;
  return dx * dx + dy * dy <= 90.5f * 90.5f;
}
static inline bool pfHudOk(int x, int y) {
  if (x < 0 || x >= PF_W || y < 0 || y >= PF_H) return false;
  const float dx = (float)x - PF_CX, dy = (float)y - PF_CY;
  return (dx * dx + dy * dy) <= PF_SAFE_R * PF_SAFE_R;
}
static inline void pfHudPx(int x, int y, uint16_t c) {
  if (pfHudOk(x, y)) pfFb[y * PF_W + x] = c;
}
static void pfHudRect(int x0, int y0, int x1, int y1, uint16_t c, bool fill, bool roundCorner) {
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      if (roundCorner && (x == x0 || x == x1) && (y == y0 || y == y1)) continue;
      const bool edge = (x == x0 || x == x1 || y == y0 || y == y1);
      if (fill || edge) pfHudPx(x, y, c);
    }
  }
}
// ---- ：5x7 点阵字体（替代旧 3x5 字模；180 分辨率下字形 5x7 → 物理 10x14px，更清晰易读）----
static int pfText57Width(const char *s, int scale) {
  int n = 0;
  while (s && *s) { n++; s++; }
  return n > 0 ? (n * 6 - 1) * scale : 0;
}
static void pfHudText57(int x, int y, const char *s, uint16_t color, int scale) {
  if (!s) return;
  int cx = x;
  for (; *s; s++, cx += 6 * scale) {
    const unsigned ch = (unsigned char)*s;
    if (ch < 32 || ch > 126) continue;
    const uint8_t *g = PF_FONT57[ch - 32];
    for (int row = 0; row < 7; row++) {
      const uint8_t bits = g[row];
      for (int col = 0; col < 5; col++) {
        if (!((bits >> col) & 1)) continue;
        for (int sy = 0; sy < scale; sy++)
          for (int sx = 0; sx < scale; sx++)
            pfHudPx(cx + col * scale + sx, y + row * scale + sy, color);
      }
    }
  }
}
static void pfHudText57Centered(int cx, int y, const char *s, uint16_t color, int scale) {
  pfHudText57(cx - pfText57Width(s, scale) / 2, y, s, color, scale);
}
static void pfHudBrackets(int cx, int cy, int half, int arm, uint16_t c) {
  for (int i = 0; i < arm; i++) {
    pfHudPx(cx - half + i, cy - half, c);
    pfHudPx(cx - half, cy - half + i, c);
    pfHudPx(cx + half - i, cy - half, c);
    pfHudPx(cx + half, cy - half + i, c);
    pfHudPx(cx - half + i, cy + half, c);
    pfHudPx(cx - half, cy + half - i, c);
    pfHudPx(cx + half - i, cy + half, c);
    pfHudPx(cx + half, cy + half - i, c);
  }
}
static void pfFillCircle(int cx, int cy, int r, uint16_t color) {
  for (int dy = -r; dy <= r; dy++) {
    int y = cy + dy;
    if (y < 0 || y >= PF_H) continue;
    int half = (int)sqrtf((float)(r * r - dy * dy));
    int x0 = cx - half, x1 = cx + half;
    if (x0 < 0) x0 = 0; if (x1 >= PF_W) x1 = PF_W - 1;
    for (int x = x0; x <= x1; x++) pfFb[y * PF_W + x] = color;
  }
}
static void pfRingCircle(int cx, int cy, int r, uint16_t color, int thick) {
  float inner = (float)r - thick * 0.5f, outer = (float)r + thick * 0.5f;
  if (thick == 1) { inner = (float)r - 0.5f; outer = (float)r + 0.5f; }
  float in2 = inner * inner, out2 = outer * outer;
  int lim = r + thick;
  for (int dy = -lim; dy <= lim; dy++) {
    int y = cy + dy;
    if (y < 0 || y >= PF_H) continue;
    for (int dx = -lim; dx <= lim; dx++) {
      int x = cx + dx;
      if (x < 0 || x >= PF_W) continue;
      float d2 = (float)(dx * dx + dy * dy);
      if (d2 >= in2 && d2 <= out2) pfFb[y * PF_W + x] = color;
    }
  }
}

// ---- roll remap (cockpit bank): 只旋转圆屏可见区（r<=89.5），pivot (90,60) ----
static void pfApplyRoll(const PfProjection &pr) {
  if (pr.cockpit <= 0.0f || fabsf(pr.roll) < 0.035f) return;
  float s = sinf(pr.roll), c = cosf(pr.roll);
  float px = (float)PF_W * 0.5f, py = (float)PF_H * 0.3333f;
  if (!pfRollTmp) return;
  const uint16_t *src = pfFb;
  uint16_t *dst = pfRollTmp;
  uint16_t outside = PF_PALETTES[pfF.day].haze;
  const float cx = PF_CX, cy = PF_CY;
  const float rr = PF_CX - 0.5f;
  // 完全进入座舱后，y>=PF_COCKPIT_TOP 区域全部被仪表舱覆盖，无需旋转（省 ~25% 滚转开销）
  const int yLimit = (pr.cockpit >= 0.999f) ? PF_COCKPIT_TOP : PF_H;
  for (int y = 0; y < PF_H; y++) {
    uint16_t *row = dst + y * PF_W;
    if (y >= yLimit) {
      for (int x = 0; x < PF_W; x++) row[x] = outside;
      continue;
    }
    float oy = (float)y - cy;
    float rem = rr * rr - oy * oy;
    if (rem <= 0.0f) {
      for (int x = 0; x < PF_W; x++) row[x] = outside;
      continue;
    }
    int half = (int)sqrtf(rem);
    int xa = (int)cx - half; if (xa < 0) xa = 0;
    int xb = (int)cx + half; if (xb >= PF_W) xb = PF_W - 1;
    for (int x = 0; x < xa; x++) row[x] = outside;
    for (int x = xb + 1; x < PF_W; x++) row[x] = outside;
    float dy = (float)y - py;
    float dx = (float)xa - px;
    float sx = px + c * dx - s * dy;
    float sy = py + s * dx + c * dy;
    for (int x = xa; x <= xb; x++, sx += c, sy += s) {
      float fx = sx + 0.5f, fy = sy + 0.5f;
      int ix = (int)fx; if ((float)ix > fx) ix--;
      int iy = (int)fy; if ((float)iy > fy) iy--;
      row[x] = (ix >= 0 && ix < PF_W && iy >= 0 && iy < PF_H) ? src[iy * PF_W + ix] : outside;
    }
  }
  pfFb = dst;
  pfRollTmp = (uint16_t *)src;
}

// ---- ：座舱仪表舱极简（180x180 版）----
// 分割线 y=134（PF_COCKPIT_TOP，视窗 0..133）；无 SPD/ALT 行；雷达/姿态仪圆半径 r=16（ 放大），
// 圆心 (58,155)/(121,155) 紧贴底边并避开居中 25px 罗盘带。
static void pfDrawCockpit(const PfProjection &pr, const PfPalette &pal) {
  (void)pal;
  float k = pr.cockpit;
  if (k <= 0.16f) return;
  float amount = pfSmooth((k - 0.16f) / 0.84f);
  if (amount <= 0.01f) return;
  const int panelTop = PF_COCKPIT_TOP;
  int slide = (int)roundf((1.0f - amount) * (float)(PF_H - panelTop + 8));
  int top = panelTop + slide;
  if (top >= PF_H) return;
  uint16_t cBody = pfRgb565(32, 36, 48), cBody2 = pfRgb565(22, 24, 34);
  uint16_t cRim = pfRgb565(96, 102, 120), cDark = pfRgb565(12, 14, 22);
  uint16_t cBrass = pfRgb565(160, 120, 52), cBrass2 = pfRgb565(92, 68, 26);
  uint16_t cGreen0 = pfRgb565(13, 20, 3), cGreen1 = pfRgb565(40, 66, 10), cGreen2 = pfRgb565(126, 226, 70);
  uint16_t cHud = pfRgb565(164, 255, 120), cWhite = 0xFFFF;
  for (int y = top; y < PF_H; y++) {
    for (int x = 0; x < PF_W; x++) {
      if (!pfInPanelCircle(x, y)) continue;
      uint16_t c = (y == top || y == top + 1) ? cRim : (y == top + 2 ? cDark : ((x < PF_W / 2) ? cBody : cBody2));
      pfFb[y * PF_W + x] = c;
    }
  }
  const int oy = slide;
  const PfJet &p0 = pfF.jets[0];
  // --- 小型圆形仪表（：r=16 放大占满仪表区）：左雷达 (58,155)，右姿态仪 (121,155)，贴近底边 ---
  const int gaugeR = PF_GAUGE_R;
  const int rcx = 58, rcy = 155 + oy;
  const int acx = 121, acy = 155 + oy;
  if (rcy + gaugeR + 1 < PF_H && acy + gaugeR + 1 < PF_H) {
    // 左：圆形雷达
    pfFillCircle(rcx, rcy, gaugeR, cGreen0);
    pfRingCircle(rcx, rcy, gaugeR, cBrass2, 2);
    pfRingCircle(rcx, rcy, gaugeR * 2 / 3, cGreen1, 1);
    pfRingCircle(rcx, rcy, gaugeR / 3, cGreen1, 1);
    // 8 向刻度 + 扫描余晖双拖尾
    for (int k = 0; k < 8; k++) {
      const float a = (float)k * (PF_PI / 4.0f);
      const float ca = cosf(a), sa = sinf(a);
      const int len = (k & 1) ? 2 : 3;
      for (int i = 0; i < len; i++) {
        const int tx = rcx + (int)roundf(ca * (float)(gaugeR - 2 - i));
        const int ty = rcy + (int)roundf(sa * (float)(gaugeR - 2 - i));
        if (tx >= 0 && tx < PF_W && ty >= 0 && ty < PF_H) pfFb[ty * PF_W + tx] = (i == 0) ? cGreen2 : cGreen1;
      }
    }
    const float sweep = pfF.time * 2.2f;
    for (int tr = 1; tr <= 2; tr++) {
      const float sa = sweep - 0.24f * (float)tr;
      for (int i = 3; i < gaugeR - 1; i += 2) {
        const int sx = rcx + (int)roundf(cosf(sa) * (float)i);
        const int sy = rcy + (int)roundf(sinf(sa) * (float)i);
        if (sx >= 0 && sx < PF_W && sy >= 0 && sy < PF_H) pfFb[sy * PF_W + sx] = cGreen1;
      }
    }
    for (int i = 1; i < gaugeR; i++) {
      const int sx = rcx + (int)roundf(cosf(sweep) * (float)i);
      const int sy = rcy + (int)roundf(sinf(sweep) * (float)i);
      if (sx >= 0 && sx < PF_W && sy >= 0 && sy < PF_H) pfFb[sy * PF_W + sx] = cGreen2;
    }
    const float sn0 = sinf(p0.yaw), cs0 = cosf(p0.yaw);
    const int ir = gaugeR - 2;
    for (int i = 0; i < PF_FOE_MAX; i++) {
      if (!pfF.foes[i].alive) continue;
      const float dx = pfF.foes[i].pos[0] - p0.pos[0], dy = pfF.foes[i].pos[1] - p0.pos[1];
      const float rx = pfClamp((dx * cs0 - dy * sn0) / 70.0f, -1.0f, 1.0f);
      const float fwd = pfClamp(-(dx * sn0 + dy * cs0) / 70.0f, -1.0f, 1.0f);
      const int bx = rcx + (int)roundf(rx * (float)ir);
      const int by = rcy - (int)roundf(fwd * (float)ir);
      if (bx >= 0 && bx < PF_W && by >= 0 && by < PF_H) pfFb[by * PF_W + bx] = 0xFB87;
    }
    for (int i = 1; i < pfF.count; i++) {
      const float dx = pfF.jets[i].pos[0] - p0.pos[0], dy = pfF.jets[i].pos[1] - p0.pos[1];
      const int bx = rcx + (int)roundf(pfClamp((dx * cs0 - dy * sn0) / 60.0f, -1.0f, 1.0f) * (float)ir);
      const int by = rcy - (int)roundf(pfClamp(-(dx * sn0 + dy * cs0) / 60.0f, -1.0f, 1.0f) * (float)ir);
      if (bx >= 0 && bx < PF_W && by >= 0 && by < PF_H) pfFb[by * PF_W + bx] = cWhite;
    }
    pfFillCircle(rcx, rcy, 1, cHud);
    // 右：圆形姿态仪
    float cr = cosf(-pr.roll), sr = sinf(-pr.roll);
    const float pitchShift = p0.pitch * 42.0f;
    uint16_t cSky = pfRgb565(86, 150, 214), cGnd = pfRgb565(126, 88, 54);
    const int in2 = (gaugeR - 1) * (gaugeR - 1);
    for (int dy = -(gaugeR - 1); dy <= gaugeR - 1; dy++) {
      for (int dx = -(gaugeR - 1); dx <= gaugeR - 1; dx++) {
        if (dx * dx + dy * dy > in2) continue;
        const int y = acy + dy, x = acx + dx;
        if (y < 0 || y >= PF_H || x < 0 || x >= PF_W) continue;
        const float rx_ = cr * (float)dx - sr * (float)dy;
        const float ry_ = sr * (float)dx + cr * (float)dy;
        const float rp = ry_ + pitchShift;
        uint16_t c;
        if (fabsf(rp) < 2.0f) c = cWhite;
        else if (rp < 0.0f) c = cSky;
        else c = cGnd;
        if (fabsf(fabsf(rp) - 9.0f) < 1.0f && fabsf(rx_) < 6.0f) c = cWhite;
        pfFb[y * PF_W + x] = c;
      }
    }
    pfRingCircle(acx, acy, gaugeR, cBrass, 2);
    // 姿态仪 12 向刻度 + 顶部滚转指针 + 白色机标
    for (int k = 0; k < 12; k++) {
      const float a = (float)k * (PF_PI / 6.0f);
      const float ca = cosf(a), sa = sinf(a);
      const int len = (k % 3 == 0) ? 3 : 2;
      for (int i = 0; i < len; i++) {
        const int tx = acx + (int)roundf(ca * (float)(gaugeR - 2 - i));
        const int ty = acy + (int)roundf(sa * (float)(gaugeR - 2 - i));
        if (tx >= 0 && tx < PF_W && ty >= 0 && ty < PF_H) pfFb[ty * PF_W + tx] = (k % 3 == 0) ? cWhite : cBrass;
      }
    }
    {
      const int py = acy - gaugeR + 3;
      const int pts[3][2] = {{acx, py}, {acx - 1, py + 1}, {acx + 1, py + 1}};
      for (int k = 0; k < 3; k++) pfFb[pts[k][1] * PF_W + pts[k][0]] = cWhite;
    }
    for (int dx = -10; dx <= 10; dx++) {
      if (dx >= -1 && dx <= 1) continue;
      const int x = acx + dx, y = acy;
      if (x >= 0 && x < PF_W && y >= 0 && y < PF_H) pfFb[y * PF_W + x] = cBrass2;
    }
    for (int dx = -6; dx <= 6; dx++) {
      if (dx >= -1 && dx <= 1) continue;
      const int x = acx + dx, y = acy;
      if (x >= 0 && x < PF_W && y >= 0 && y < PF_H) pfFb[y * PF_W + x] = cWhite;
    }
    pfFb[acy * PF_W + acx] = cWhite;
  }
  // 风挡 A 柱框架（座舱完全展开时；在圆形安全区内）
  if (amount > 0.75f) {
    const uint16_t cFrame = pfRgb565(40, 46, 62), cFrameHi = pfRgb565(88, 96, 118);
    for (int k = 0; k <= 40; k++) {
      const int y = 133 - k;
      const int xl = 21 - (k * 15) / 40;
      const int xr = 159 + (k * 15) / 40;
      if (pfHudOk(xl, y)) pfFb[y * PF_W + xl] = cFrame;
      if (pfHudOk(xl - 1, y)) pfFb[y * PF_W + xl - 1] = cFrameHi;
      if (pfHudOk(xr, y)) pfFb[y * PF_W + xr] = cFrame;
      if (pfHudOk(xr + 1, y)) pfFb[y * PF_W + xr + 1] = cFrameHi;
    }
  }
  // 风挡绿色准星（cyH=45 对应旧版 90px 物理位置）
  if (amount > 0.55f) {
    const int cxH = PF_W / 2, cyH = 45;
    for (int d = -4; d <= 4; d++) {
      pfFb[cyH * PF_W + cxH + d] = cHud;
      pfFb[(cyH + d) * PF_W + cxH] = cHud;
    }
    for (int d = 15; d <= 28; d++) {
      pfFb[cyH * PF_W + cxH - d] = cHud;
      pfFb[cyH * PF_W + cxH + d] = cHud;
    }
    float ladder = p0.pitch * 54.0f;
    for (int n = -1; n <= 1; n++) {
      int ly = cyH + (int)roundf(ladder + (float)n * 13.0f);
      int half = (n == 0) ? 12 : 8;
      if (ly > 24 && ly < PF_COCKPIT_TOP - 4) {
        for (int d = -half; d <= half; d++) {
          if (abs(d) < 4) continue;
          pfFb[ly * PF_W + cxH + d] = (n == 0) ? cHud : cGreen2;
        }
      }
    }
  }
}

// ---------------------------------------------------------------------------
// //：战斗 HUD（180x180：圆内安全区 r<=90；5x7 字体；顶部血量居中贴顶、
// 顶部 K/L 弧形两侧 + 居中血量格/导弹绿短线；右上角不再显示 FPS；边缘敌机点始终贴边 R=83.5；底部 25px 罗盘带）
// ---------------------------------------------------------------------------
static float pfHeadingDeg() {
  if (!gPfFlight) return 0.0f;
  float h = pfF.jets[0].yaw * (180.0f / PF_PI);
  h = fmodf(h, 360.0f);
  if (h < 0.0f) h += 360.0f;
  return h;
}

static void pfHudDotMark(int cx, int cy, uint16_t fill, uint16_t ring) {
  for (int dy = -5; dy <= 5; dy++) {
    for (int dx = -5; dx <= 5; dx++) {
      const int d2 = dx * dx + dy * dy;
      if (d2 <= 13) pfHudPx(cx + dx, cy + dy, fill);
      else if (d2 <= 24) pfHudPx(cx + dx, cy + dy, ring);
    }
  }
}

// 底部航向罗盘带（x=77..101,y=160..175 = 25×16，宽度较 的 50 缩短 50%）：
// 深蓝底圆角 + 随航向平滑滚动的 N/E/S/W 字母（5x7）+ 30° 刻度 + 底部白色中心标；两侧蓝/黄状态条已移除。
static void pfDrawCompassTape() {
  const int x0 = 77, x1 = 101, y0 = PF_COMPASS_Y, y1 = PF_COMPASS_Y + 15;
  const int cx = 89;                        // 25px 带几何中心 (77+101)/2 = 89
  const uint16_t cBg = pfRgb565(10, 26, 58), cEdge = pfRgb565(26, 56, 110);
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      if (!pfInRoundRect(x, y, x0, y0, x1, y1, 3)) continue;
      const bool border = !pfInRoundRect(x, y, x0 + 1, y0 + 1, x1 - 1, y1 - 1, 2);
      pfHudPx(x, y, border ? cEdge : cBg);
    }
  }
  const float heading = pfHeadingDeg();
  const float ppd = 0.15f;   // 半宽 12.5px：带内可视约 ±80°，字母中心可见 ±46°
  const int dStart = ((int)floorf((heading - 90.0f) / 30.0f)) * 30;
  const int dEnd = (int)ceilf((heading + 90.0f) / 30.0f) * 30;
  for (int d = dStart; d <= dEnd; d += 30) {
    float delta = (float)d - heading;
    while (delta > 180.0f) delta -= 360.0f;
    while (delta < -180.0f) delta += 360.0f;
    const int ix = (int)floorf((float)cx + delta * ppd + 0.5f);
    int dm = d % 360; if (dm < 0) dm += 360;
    if (dm % 90 == 0) {
      if (ix - 2 < x0 + 3 || ix + 2 > x1 - 3) continue;
      const char s[2] = {"NESW"[dm / 90], 0};
      pfHudText57(ix - 2, y0 + 4, s, (fabsf(delta) < 15.0f) ? 0xFFFB : 0xF7BE, 1);
    } else {
      if (ix < x0 + 2 || ix > x1 - 2) continue;
      const uint16_t cTick = (fabsf(delta) < 20.0f) ? 0xBDF7 : 0x8410;
      for (int yy = y0 + 7; yy <= y0 + 9; yy++) pfHudPx(ix, yy, cTick);
    }
  }
  // fixed centre notch (bottom edge)
  pfHudPx(88, y1 - 2, 0xFFFF); pfHudPx(89, y1 - 2, 0xFFFF); pfHudPx(90, y1 - 2, 0xFFFF);
  pfHudPx(88, y1 - 1, 0xFFFF); pfHudPx(89, y1 - 1, 0xFFFF); pfHudPx(90, y1 - 1, 0xFFFF);
}

// 圆屏边缘敌机方位/数量标记：始终贴边 R=PF_EDGE_R(83.5)，重叠只沿圆弧切向错开（±13/±26/±39px 弧长），
// 绝不向内缩到战机附近；后部/罗盘带附近也保持在边缘并画在罗盘带之上。
static void pfDrawEdgeDots() {
  if (pfF.gameOver) return;
  const PfJet &pj = pfF.jets[0];
  const float sy = sinf(pj.yaw), cyw = cosf(pj.yaw);
  int px[PF_FOE_MAX], py[PF_FOE_MAX], pn = 0;
  const uint16_t cCalm = pfRgb565(255, 238, 158);
  const uint16_t cAtk = pfRgb565(255, 138, 110);
  const uint16_t cOut = pfRgb565(8, 10, 18);
  static const int kArcOff[7] = {0, 13, -13, 26, -26, 39, -39};
  for (int i = 0; i < PF_FOE_MAX; i++) {
    const PfFoe &f = pfF.foes[i];
    if (!f.alive) continue;
    const float dx = f.pos[0] - pj.pos[0], dy = f.pos[1] - pj.pos[1];
    const float fwd = dx * sy - dy * cyw;
    const float right = dx * cyw + dy * sy;
    const float rel = atan2f(right, fwd);
    const float distH = sqrtf(dx * dx + dy * dy);
    const bool atk = (f.phase == 0 && distH < 185.0f);
    int cx = 0, cy = 0;
    for (int attempt = 0; attempt < 7; attempt++) {
      const float ang = rel + (float)kArcOff[attempt] / PF_EDGE_R;
      cx = (int)floorf(PF_CX + sinf(ang) * PF_EDGE_R + 0.5f);
      cy = (int)floorf(PF_CY - cosf(ang) * PF_EDGE_R + 0.5f);
      bool clash = false;
      for (int k = 0; k < pn && !clash; k++) {
        const int ddx = cx - px[k], ddy = cy - py[k];
        if (ddx * ddx + ddy * ddy < 121) clash = true;
      }
      if (!clash) break;
    }
    pfHudDotMark(cx, cy, atk ? cAtk : cCalm, cOut);
    if (pn < PF_FOE_MAX) { px[pn] = cx; py[pn] = cy; pn++; }
  }
}

// 加力速度线（boost 时径向短线自屏幕边缘掠过；不进入座舱仪表区）
static void pfDrawSpeedLines(const PfProjection &pr, bool cockpit) {
  (void)pr;
  float eff = pfF.boost;
  if (pfF.jets[0].stunt >= 0.0f && eff < 0.72f) eff = 0.72f;   // 横滚/闪避特技也有速度线反馈
  if (pfF.loopActive && eff < 0.85f) eff = 0.85f;              // 上翻机动速度线
  const float b = pfClamp(eff, 0.0f, 1.0f);
  if (b < 0.12f) return;
  const int count = 10 + (int)(b * 14.0f);
  const uint32_t tick = (uint32_t)(pfF.time * 24.0f);
  const uint16_t col0 = (b > 0.55f) ? 0xE7FF : 0xC6BE;
  for (int i = 0; i < count; i++) {
    const uint32_t h = pfHash8((uint32_t)(i * 131 + tick * 977 + 17));
    const uint32_t h2 = pfHash8((uint32_t)(i * 57 + tick * 311 + 91));
    const float ang = ((float)h / 255.0f) * PF_TAU;
    const float r0 = 64.0f + (float)h2 / 255.0f * 15.0f;
    const float len = (4.0f + (float)((h >> 3) & 15) * 0.55f) * (0.55f + 0.65f * b);
    const float sx = sinf(ang), cyv = -cosf(ang);
    const int n = (int)len;
    for (int k = 0; k < n; k++) {
      const float rr = r0 + (float)k;
      if (rr >= 87.0f) break;
      const int x = (int)floorf(PF_CX + sx * rr + 0.5f);
      const int y = (int)floorf(PF_CY + cyv * rr + 0.5f);
      if (cockpit && y >= PF_COCKPIT_TOP - 2) continue;
      pfHudPx(x, y, (k < 2) ? col0 : ((k < 4) ? 0x8DFF : 0x4D5F));
    }
  }
}

// 敌机导弹锁定/来袭警告（顶部居中红色告警盒 + 距离 + 锁定进度条 + 来袭方向边缘标记）
static void pfDrawThreatWarning(const PfProjection &pr) {
  (void)pr;
  if (!gPfFlight || pfF.gameOver) return;
  const bool incoming = pfF.emCount > 0;
  const bool locking = !incoming && pfF.emLock > 0.06f;
  if (!incoming && !locking) return;
  char buf[20];
  if (incoming) snprintf(buf, sizeof(buf), "MSL %d", (int)(pfF.emDist + 0.5f));
  else snprintf(buf, sizeof(buf), "MSL LOCK");
  const int w = pfText57Width(buf, 1);
  const int bw = pfMax(w + 10, 58);
  const int bx0 = PF_W / 2 - bw / 2, bx1 = PF_W / 2 + bw / 2;
  const int by0 = 34, by1 = 45;
  const uint16_t cRed = pfRgb565(255, 64, 56), cRedDim = pfRgb565(96, 18, 18), cDark = 0x0861;
  const float urg = incoming ? pfClamp(1.0f - pfF.emDist / 120.0f, 0.0f, 1.0f) : 0.0f;
  const bool blink = (((int)(pfF.time * (incoming ? (10.0f + 8.0f * urg) : 7.0f))) & 1) == 0;
  for (int y = by0; y <= by1; y++) {
    for (int x = bx0; x <= bx1; x++) {
      const bool edge = (x == bx0 || x == bx1 || y == by0 || y == by1);
      pfHudPx(x, y, edge ? (blink ? cRed : cRedDim) : cDark);
    }
  }
  const int tx = PF_W / 2 - w / 2;
  if (locking) {
    const int inner = bw - 6;
    const int fillW = (int)(pfClamp(pfF.emLock, 0.0f, 1.0f) * (float)inner + 0.5f);
    for (int x = bx0 + 3; x <= bx1 - 3; x++)
      for (int y = 43; y <= 44; y++) pfHudPx(x, y, (x < bx0 + 3 + fillW) ? cRed : cRedDim);
    pfHudText57(tx, 35, buf, blink ? 0xFFFB : cRed, 1);
  } else {
    pfHudText57(tx, 36, buf, blink ? 0xFFFB : cRed, 1);
  }
  if (incoming) {
    const float ang = pfF.emBearing;
    const int mx = (int)floorf(PF_CX + sinf(ang) * 77.0f + 0.5f);
    const int my = (int)floorf(PF_CY - cosf(ang) * 77.0f + 0.5f);
    for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
      const int d2 = dx * dx + dy * dy;
      if (d2 <= 4) pfHudPx(mx + dx, my + dy, blink ? cRed : 0xFFFB);
      else if (d2 <= 12) pfHudPx(mx + dx, my + dy, 0x0000);
    }
  }
}

static void pfDrawCombatHud(const PfProjection &pr, const PfPalette &pal) {
  (void)pal;
  if (!gPfFlight) return;
  const bool cockpit = pr.cockpit > 0.5f;
  const PfJet &pj = pfF.jets[0];
  const uint16_t cWhite = 0xFFFF, cHud = 0xFF36, cPink = 0xFCCE, cDim = 0x428D, cGreen = 0x07E6;
  const bool locked = (pfF.lockTarget >= 0 && pfF.lockProg >= 1.0f && pfF.foes[pfF.lockTarget].alive);
  char buf[32];

  // --- ：加力速度线（先画，后续 HUD 元素覆盖其上）---
  if (!pfF.gameOver) pfDrawSpeedLines(pr, cockpit);
  // --- 准星括号（CHASE/TOP 机头前方瞄准点；COCKPIT 用自身绿色准星）---
  const float sn = sinf(pr.yaw), cs = cosf(pr.yaw);
  if (!cockpit && !pfF.gameOver) {
    const float ap[3] = {pj.pos[0] + sinf(pj.yaw) * 120.0f, pj.pos[1] - cosf(pj.yaw) * 120.0f, pj.pos[2]};
    PfProjPoint pp;
    if (pfProjectWithYaw(pr, ap, sn, cs, &pp)) {
      const int cx = (int)(pp.x + 0.5f), cy = (int)(pp.y + 0.5f);
      if (cx > 14 && cx < PF_W - 14 && cy > 38 && cy < PF_H - 38) pfHudBrackets(cx, cy, 13, 4, 0xF98E);
    }
  }
  // --- 锁定目标括号（橙→绿）---
  if (!pfF.gameOver && pfF.lockTarget >= 0 && pfF.foes[pfF.lockTarget].alive) {
    PfProjPoint pp;
    if (pfProjectWithYaw(pr, pfF.foes[pfF.lockTarget].pos, sn, cs, &pp)) {
      const int cx = (int)(pp.x + 0.5f), cy = (int)(pp.y + 0.5f);
      if (locked) {
        // 满锁：括弧收缩脉冲 + 白/绿闪烁
        const bool pulse = (((int)(pfF.time * 10.0f)) & 1) != 0;
        pfHudBrackets(cx, cy, pulse ? 11 : 12, 5, pulse ? 0xFFFF : cGreen);
      } else {
        // 锁定中：括弧随进度 16→11 收缩（橙色）
        const float lp = pfClamp(pfF.lockProg, 0.0f, 1.0f);
        const int half = 16 - (int)(lp * 5.0f + 0.5f);
        pfHudBrackets(cx, cy, half, 4, 0xFD20);
      }
    }
  }

  // --- 受击红边（Bayer 抖动，持续 ~0.45s；圆内环 r>70）---
  if (pfF.hurtT > 0.0f) {
    const int lv = (int)(pfF.hurtT / 0.45f * 3.0f) + 1;
    for (int y = 6; y < PF_H - 6; y++) {
      for (int x = 6; x < PF_W - 6; x++) {
        const float dx = (float)x - PF_CX, dy = (float)y - PF_CY;
        if (dx * dx + dy * dy > 70.0f * 70.0f && (((x + y) & 3) < lv)) pfHudPx(x, y, 0xF800);
      }
    }
  }

  // --- 底部：罗盘带缩短 50%（x77..101,y160..175）； 已移除左右蓝/黄条 ---
  pfDrawCompassTape();
  // --- 圆屏边缘敌机方位/数量小圆点（在罗盘之上，始终贴边）---
  pfDrawEdgeDots();

  // --- 顶部弧形 HUD：居中对称贴顶弧度排列 ---
  // 中间：6 格 HP（y=5..10）+ 其正下方 6 条导弹余量绿色短线（y=13..14，亮=可用/暗=空）
  const bool blink = (pfF.invulnT > 0.0f) && (((int)(pfF.time * 12.0f)) & 1);
  const int hpX0 = (PF_W - (PF_PLAYER_MAX_HP * 5 + (PF_PLAYER_MAX_HP - 1) * 2)) / 2;   // 70
  for (int i = 0; i < PF_PLAYER_MAX_HP; i++) {
    const int x0 = hpX0 + i * 7;
    const uint16_t c = (i < pfF.hp) ? (blink ? 0xFFFB : cPink) : cDim;
    for (int y = 5; y <= 10; y++)
      for (int dx = 0; dx < 5; dx++) pfHudPx(x0 + dx, y, c);
  }
  {
    const uint16_t cMslOn = 0x07E6, cMslOff = 0x01C8;   // 绿色短线（导弹余量）/ 暗绿（已用）
    for (int i = 0; i < PF_MSL_MAX_AMMO; i++) {
      const int x0 = hpX0 + i * 7;
      const uint16_t c = (i < pfF.missiles) ? cMslOn : cMslOff;
      for (int y = 13; y <= 14; y++)
        for (int dx = 0; dx < 5; dx++) pfHudPx(x0 + dx, y, c);
    }
  }

  // --- ：顶部居中当前分数（HP/导弹下方 y17..23）+ 连击倍率（x2..x5）---
  snprintf(buf, sizeof(buf), "%d", pfF.score);
  {
    const int sw = pfText57Width(buf, 1);
    pfHudText57Centered(PF_W / 2 + 1, 18, buf, 0x0000, 1);
    pfHudText57Centered(PF_W / 2, 17, buf, 0xFFFB, 1);
    if (pfF.combo >= 2 && pfF.comboT > 0.0f) {
      char cb[8];
      snprintf(cb, sizeof(cb), "x%d", pfF.combo > 5 ? 5 : pfF.combo);
      const int cw = pfText57Width(cb, 1);
      int mx = PF_W / 2 + sw / 2 + 4;
      if (mx + cw > 124) mx = 124 - cw;
      pfHudText57(mx + 1, 18, cb, 0x0000, 1);
      pfHudText57(mx, 17, cb, pfRgb565(255, 176, 64), 1);
    }
  }

  // --- 顶部弧形两侧字符（：K+击落数 / L+关卡数，沿顶弧对称排布，贴顶贴近圆边；
  // 绘制在边缘点之后 + 1px 黑阴影保证可读）---
  snprintf(buf, sizeof(buf), "K%d", pfF.kills);
  {
    const int kw = pfText57Width(buf, 1);
    const int kx = 41 - kw / 2;
    pfHudText57(kx + 1, 25, buf, 0x0000, 1);
    pfHudText57(kx, 24, buf, cHud, 1);
  }
  snprintf(buf, sizeof(buf), "L%d", pfF.level);
  {
    const int lw = pfText57Width(buf, 1);
    const int lx = 138 - lw / 2;
    pfHudText57(lx + 1, 25, buf, 0x0000, 1);
    pfHudText57(lx, 24, buf, cHud, 1);
  }

  // --- ：敌机导弹锁定/来袭警告（在顶部 K/L 下方，覆盖提示胶囊层）---
  pfDrawThreatWarning(pr);

  if (pfF.bannerT > 0.0f && pfF.banner[0]) {
    const int w = pfText57Width(pfF.banner, 2);
    const int x = PF_W / 2 - w / 2, y = 48;
    pfHudText57(x + 2, y + 2, pfF.banner, 0x0000, 2);
    pfHudText57(x, y, pfF.banner, 0xFEA0, 2);
  }

  // --- ：得分/补给飘字（世界投影上浮，末段闪烁淡出；结算面板显示时跳过）---
  if (!pfF.gameOver) {
    for (int i = 0; i < PF_POPUP_MAX; i++) {
      const PfPopup &pp = pfF.popups[i];
      if (!pp.alive || pp.age >= 0.9f) continue;
      PfProjPoint sp;
      float wp[3] = {pp.pos[0], pp.pos[1], pp.pos[2]};
      if (!pfProjectWithYaw(pr, wp, sn, cs, &sp)) continue;
      if (sp.m <= 0.0f) continue;
      if (sp.x < -10.0f || sp.x > (float)PF_W + 10.0f || sp.y < -10.0f || sp.y > (float)PF_H + 10.0f) continue;
      const int tw = pfText57Width(pp.text, 1);
      const int px = (int)(sp.x + 0.5f) - tw / 2;
      const int py = (int)(sp.y + 0.5f) - 12 - (int)(pp.age * 13.0f);
      if (pp.age > 0.60f && (((int)(pp.age * 30.0f)) & 1)) continue;
      pfHudText57(px + 1, py + 1, pp.text, 0x0000, 1);
      pfHudText57(px, py, pp.text, pp.color, 1);
    }
  }

  // --- 结算覆盖面板（：分数、最高分+段位、新纪录/最高连击）---
  if (pfF.gameOver) {
    pfHudRect(12, 56, 167, 137, 0x0861, true, true);
    pfHudRect(12, 56, 167, 137, cHud, false, true);
    pfHudText57Centered(PF_W / 2, 61, "RUN COMPLETE", 0xFD40, 2);
    snprintf(buf, sizeof(buf), "%d JETS  LV %d", pfF.kills, pfF.level);
    pfHudText57Centered(PF_W / 2, 82, buf, cHud, 1);
    snprintf(buf, sizeof(buf), "SCORE %d", pfF.score);
    pfHudText57Centered(PF_W / 2, 93, buf, 0xFFFB, 1);
    const int bestS = (pfF.bestScore > gPfBestScore) ? pfF.bestScore : gPfBestScore;
    snprintf(buf, sizeof(buf), "BEST %d %s", bestS, pfRankName(bestS));
    pfHudText57Centered(PF_W / 2, 104, buf, pfF.newBest ? cGreen : cWhite, 1);
    if (pfF.newBest) {
      pfHudText57Centered(PF_W / 2, 115, "NEW BEST!", 0xFFFB, 1);
    } else if (pfF.maxCombo > 1) {
      snprintf(buf, sizeof(buf), "MAX COMBO x%d", pfF.maxCombo > 5 ? 5 : pfF.maxCombo);
      pfHudText57Centered(PF_W / 2, 115, buf, 0xFFFB, 1);
    }
    pfHudText57Centered(PF_W / 2, 127, "TAP TO RETRY", 0xFDED, 1);
  }
}

// 底部单行轮播提示条（深色圆角胶囊 + 5x7 白字；1.2s/条，6s 后收起，不再遮挡顶部 HUD）
static void pfDrawHint(const PfProjection &pr) {
  (void)pr;
  if (pfF.hintTime >= 6.0f || pfF.gameOver) return;
  if (pfF.emCount > 0 || pfF.emLock > 0.06f) return;   // 告警时让位
  static const char *const tips[6] = {"TILT TO FLY", "LEFT: FIRE 2X: MSL", "RIGHT TAP: DODGE", "RIGHT HOLD: BOOST", "SWIPE UP R: LOOP", "PWR: VIEW  2X: EXIT"};
  int idx = (int)(pfF.hintTime / 1.0f);
  if (idx < 0) idx = 0;
  if (idx > 5) idx = 5;
  if (pfF.hintTime > 5.55f && (((int)(pfF.time * 24.0f)) & 1)) return;
  const char *s = tips[idx];
  const int w = pfText57Width(s, 1);
  const int x = PF_W / 2 - w / 2;
  const int y = 35;          // K/L 行(y24..30)下方、地平线/机尾上方；不遮挡尾焰与座舱
  const int px0 = x - 5, px1 = x + w + 4, py0 = y - 2, py1 = y + 8;
  for (int yy = py0; yy <= py1; yy++)
    for (int xx = px0; xx <= px1; xx++)
      if (pfInRoundRect(xx, yy, px0, py0, px1, py1, 3)) pfHudPx(xx, yy, 0x0861);
  pfHudText57(x + 1, y + 1, s, 0x0000, 1);
  pfHudText57(x, y, s, 0xFFFF, 1);
}

// ---- frame render / present ----
static uint16_t pfStreamPalDummy;
static void pfStreamFillRow(uint16_t *dstSwapped, int py, int w, void *ctx) {
  (void)ctx;
  int ly = PF_CROP + (py >> 1);   // benchmark: 2x2 point-to-point (180x180 -> 360x360)
  if (ly >= PF_H) ly = PF_H - 1;
  const uint16_t *src = pfFb + ly * PF_W + PF_CROP;
  const int span = w >> 1;
  for (int i = 0; i < span && i < PF_SPAN; i++) {
    uint16_t v = src[i];
    uint16_t s = (uint16_t)((v >> 8) | (v << 8));
    dstSwapped[0] = s; dstSwapped[1] = s;
    dstSwapped += 2;
  }
}

static uint32_t pfStPrep = 0, pfStTerrain = 0, pfStSky = 0, pfStTrails = 0, pfStSmoke = 0,
                pfStJets = 0, pfStRoll = 0, pfStCock = 0, pfStHint = 0;
static uint32_t pfStProj = 0, pfStFoes = 0, pfStHud = 0;

static void pfRenderFrame() {
  const PfPalette &pal = PF_PALETTES[pfF.day];
  uint32_t t0 = micros();
  PfProjection pr = pfFlightProjection(PF_W, PF_H);
  // 受击/爆炸屏幕震动（仅画面相机 center 偏移，不影响 HUD/弹道判定）
  if (pfF.shakeT > 0.0f && pfF.shakeAmp > 0.0f) {
    float sk = pfF.shakeT / pfMax(pfF.shakeDur, 0.01f);
    if (sk > 1.0f) sk = 1.0f;
    const float ph = pfF.time * 96.0f;
    pr.center[0] += cosf(ph * 1.7f) * pfF.shakeAmp * sk;
    pr.center[1] += sinf(ph * 2.3f) * pfF.shakeAmp * sk;
  }
  // clear depth / columns
  {
    uint32_t *zq = (uint32_t *)pfZ;
    for (int i = 0; i < PF_W * PF_H / 2; i++) zq[i] = 0x7FFF7FFFu;
  }
  for (int i = 0; i < PF_W; i++) { pfCols[i] = PF_H; pfColsAll[i] = PF_H; }
  PfPreparedTerrain pt;
  pfPrepareTerrain(pr, pal, pt);
  uint32_t t1 = micros(); pfStPrep = t1 - t0;
  pfDrawWorld(pr, pt, pal);
  uint32_t t2 = micros(); pfStTerrain = t2 - t1;
  pfDrawSky(pr, pal);
  uint32_t t3 = micros(); pfStSky = t3 - t2;
  pfDrawTrails(pr, pal);
  uint32_t t4 = micros(); pfStTrails = t4 - t3;
  pfDrawSmoke(pr, pal);
  uint32_t t5 = micros(); pfStSmoke = t5 - t4;
  pfDrawProjectiles(pr, pal);
  uint32_t t6 = micros(); pfStProj = t6 - t5;
  pfDrawFoes(pr, pal);
  uint32_t t7 = micros(); pfStFoes = t7 - t6;
  pfDrawJets(pr, pal);
  pfDrawExhaust(pr, pal);   // 屏幕空间尾焰，逐像素做场景深度测试（不会穿出前景地形/机体）
  uint32_t t8 = micros(); pfStJets = t8 - t7;
  pfApplyRoll(pr);
  uint32_t t9 = micros(); pfStRoll = t9 - t8;
  pfDrawCockpit(pr, pal);
  uint32_t t10 = micros(); pfStCock = t10 - t9;
  pfDrawCombatHud(pr, pal);
  uint32_t t11 = micros(); pfStHud = t11 - t10;
  pfDrawHint(pr);
  uint32_t t12 = micros(); pfStHint = t12 - t11;
}

static void pfPresent() {
  if (!pfFb) return;
  fastPushStreamRows(0, 0, PF_VIEW, PF_VIEW, pfStreamFillRow, nullptr);
}

// ---------------------------------------------------------------------------
// Snapshot / debug
// ---------------------------------------------------------------------------
const uint16_t *pixelFlightViewPtr() { return pfViewMem; }
void pixelFlightPrepareSnapshot() {
  if (!gPfActive || !pfFb) return;
  if (!pfViewMem) pfViewMem = (uint16_t *)ps_malloc((size_t)PF_VIEW * PF_VIEW * sizeof(uint16_t));
  if (!pfViewMem) { Serial.println("[pf] snapshot view alloc failed (ignore)"); return; }
  uint16_t *dst = pfViewMem;
  for (int ly = 0; ly < PF_SPAN; ly++) {
    const uint16_t *src = pfFb + (ly + PF_CROP) * PF_W + PF_CROP;
    for (int k = 0; k < 2; k++) {
      uint16_t *row = dst;
      for (int lx = 0; lx < PF_SPAN; lx++) {
        uint16_t c = src[lx];
        row[0] = c; row[1] = c;
        row += 2;
      }
      dst += PF_VIEW;
    }
  }
}

void pixelFlightPrintState() {
  if (!gPfFlight) {
    Serial.setTxTimeoutMs(300);
    Serial.printf("PF active=%d not-initialized heap_int=%u psram=%u\n", (int)gPfActive,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    Serial.setTxTimeoutMs(0);
    return;
  }
  PfProjection pr = pfFlightProjection(PF_W, PF_H);
  const PfJet &j = pfF.jets[0];
  Serial.setTxTimeoutMs(300);
  Serial.printf("PF active=%d view=%d day=%d jets=%d time=%.2f x=%.1f y=%.1f alt=%.1f yaw=%.3f pitch=%.3f roll=%.3f speed=%.1f boost=%.2f chase=%.2f cockpit=%.2f hint=%.2f\n",
                (int)gPfActive, pfF.view, pfF.day, pfF.count, pfF.time, j.pos[0], j.pos[1], j.pos[2],
                j.yaw, j.pitch, j.roll, pfF.speed, pfF.boost, pfF.chase[2], pfF.cockpit[2], pfF.hintTime);
  Serial.printf("PFCAM persp=%.5f scale=%.4f slope=%.3f center=%.1f,%.1f pos=%.1f,%.1f,%.1f roll=%.3f alpha=%.2f\n",
                pr.persp, pr.scale, pr.slope, pr.center[0], pr.center[1],
                pr.pos[0], pr.pos[1], pr.pos[2], pr.roll, pr.jetAlpha);
  Serial.printf("PFCTL touch=%d zone=%d ptr=%d(%.0f,%.0f) hold=%d holdMs=%lu idle=%.2f stunt=%.2f boostHeld=%d loop=%d loopT=%.2f\n",
                (int)gPfTDown, (int)gPfTouchZone, (int)pfF.ctl.hasPointer, pfF.ctl.pointer[0], pfF.ctl.pointer[1],
                (int)pfF.ctl.holding, (unsigned long)(pfF.ctl.holdTime * 1000.0f), pfF.ctl.pointerIdle, j.stunt,
                (int)gPfBoostHeld, (int)pfF.loopActive, pfF.loopT);
  Serial.printf("PFPERF frames=%u renderUs=%u pushUs=%u fps=%.1f cpu=%u heap_int=%u psram=%u\n",
                (unsigned)pfFrames, (unsigned)pfLastRenderUs, (unsigned)pfLastPushUs, pfFps,
                (unsigned)getCpuFrequencyMhz(),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  Serial.printf("PFSTAGE prep=%u terrain=%u sky=%u trails=%u smoke=%u jets=%u roll=%u cockpit=%u hint=%u rows=%u samples=%u proj=%u foes=%u hud=%u\n",
                (unsigned)pfStPrep, (unsigned)pfStTerrain, (unsigned)pfStSky, (unsigned)pfStTrails,
                (unsigned)pfStSmoke, (unsigned)pfStJets, (unsigned)pfStRoll, (unsigned)pfStCock,
                (unsigned)pfStHint, (unsigned)pfStatRows, (unsigned)pfStatSamples,
                (unsigned)pfStProj, (unsigned)pfStFoes, (unsigned)pfStHud);
  int pfAcesAlive = 0, pfDropsAlive = 0;
  for (int i = 0; i < PF_FOE_MAX; i++) if (pfF.foes[i].alive && pfF.foes[i].kind == 1) pfAcesAlive++;
  for (int i = 0; i < PF_DROP_MAX; i++) if (pfF.drops[i].alive) pfDropsAlive++;
  Serial.printf("PFCOMBAT level=%d kills=%d score=%d hp=%d maxHp=%d missiles=%d foes=%d cap=%d best=%d spawnT=%.2f lock=%d lockProg=%.2f lockFull=%.2f lockFired=%d foeSpd=%.0f invuln=%.2f dodgeCd=%.2f dodgeInv=%.2f gunHeld=%d bannerT=%.2f gameOver=%d bestScore=%d combo=%d mult=%d maxCombo=%d comboT=%.2f aces=%d drops=%d newBest=%d shake=%.2f emLock=%.2f emMsl=%d emDist=%.0f evaded=%d loopCd=%.2f\n",
                pfF.level, pfF.kills, pfF.score, pfF.hp, PF_PLAYER_MAX_HP, pfF.missiles, pfAliveFoes(), pfFoeCap(),
                (pfF.best > gPfBestKills) ? pfF.best : gPfBestKills, pfF.spawnT,
                pfF.lockTarget, pfF.lockProg, pfF.lockFullT, (int)pfF.lockFired, pfFoeSpeed(pfF.level),
                pfF.invulnT, pfF.dodgeCd, pfF.dodgeInvT,
                (int)gPfGunHeld, pfF.bannerT, (int)pfF.gameOver,
                (pfF.bestScore > gPfBestScore) ? pfF.bestScore : gPfBestScore,
                pfF.combo, (pfF.combo > 5 ? 5 : pfF.combo), pfF.maxCombo, pfF.comboT, pfAcesAlive, pfDropsAlive,
                (int)pfF.newBest, pfF.shakeT,
                pfF.emLock, pfF.emCount, (pfF.emCount > 0 ? pfF.emDist : 0.0f), pfF.evaded, pfF.loopCd);
  Serial.printf("PFHUD heading=%.1f edgeDots=%d panelTop=%d compassY=%d compassW=%d compassH=%d gauge=circ%d gaugeR=%d gaugeLx=%d gaugeRx=%d gaugeCy=%d resW=%d resH=%d pixelScale=%d\n",
                pfHeadingDeg(), pfAliveFoes(), PF_COCKPIT_TOP, PF_COMPASS_Y, 25, 16, PF_GAUGE_R, PF_GAUGE_R, 58, 121, 155, PF_W, PF_H, PF_VIEW / PF_W);
  Serial.printf("PFAUDIO wanted=%d running=%d ev=%u blocks=%u peak=%u err=%u plays=%u,%u,%u,%u gunG=%.2f engG=%.2f gun=%d lock=%d lockProg=%.2f engTgt=%.2f warn=%d warnProx=%.2f\n",
                (int)sPfAudWanted, (int)sPfAudRunning, (unsigned)sPfAudEvCount, (unsigned)sPfAudBlocks,
                (unsigned)sPfAudPeak, (unsigned)sPfAudErr,
                (unsigned)sPfAudClipPlays[PF_AUD_CLIP_EXPLOSION], (unsigned)sPfAudClipPlays[PF_AUD_CLIP_MISSILE],
                (unsigned)sPfAudClipPlays[PF_AUD_CLIP_HIT], (unsigned)sPfAudClipPlays[PF_AUD_CLIP_ROLL],
                (double)sPfAudDbgGun, (double)sPfAudDbgEng, (int)sPfAudGunOn, (int)sPfAudLockState,
                (double)sPfAudLockProg, (double)sPfAudEngineTgt, (int)sPfAudWarnState, (double)sPfAudWarnProx);
  Serial.printf("PFIMU on=%d cal=%d bank=%.1f pitch=%.1f turn=%.2f climb=%.2f zeroAng=%.1f zeroPitch=%.1f grav=%.2f,%.2f,%.2f dbg=%d\n",
                (int)gPfImuOn, (int)gPfImuCalOk, gPfImuBankDeg, gPfImuPitchDeg, pfF.imuTurn, pfF.imuPitch,
                gPfImuZeroAng * (180.0f / PF_PI), gPfImuZeroPitch * (180.0f / PF_PI),
                gPfImuDbgEn ? gPfImuDbgAx : 0.0f, gPfImuDbgEn ? gPfImuDbgAy : 0.0f, gPfImuDbgEn ? gPfImuDbgAz : 0.0f,
                (int)gPfImuDbgEn);
  Serial.setTxTimeoutMs(0);
}

// ---------------------------------------------------------------------------
// Input / power / lifecycle
// ---------------------------------------------------------------------------
static bool sPfPwrPrev = false, sPfPwrTapPending = false;
static uint32_t sPfPwrDownAt = 0, sPfPwrTapAt = 0;

static void pfOnTouchDown(int gx, int gy) {
  gPfTDown = true;
  gPfTMiss = 0;
  if (gx < 0) gx = 0; else if (gx >= PF_W) gx = PF_W - 1;
  if (gy < 0) gy = 0; else if (gy >= PF_H) gy = PF_H - 1;
  gPfTouchGX = (int16_t)gx;
  gPfTouchGY = (int16_t)gy;
  if (gPfImuOn) {
    // IMU 模式触屏手势：
    // 左半屏：按住=机枪连射；双击=手动发射导弹（需绿锁）
    // 右半屏：单击(松手<220ms)=闪避；长按(>=220ms)=加速飞行(松开停止)；自下往上滑=360°上翻机动
    gPfTouchActive = false;
    gPfGunHeld = false;
    gPfBoostHeld = false;
    gPfTouchZone = 0;
    gPfRightGestureUsed = false;
    gPfRightSwiped = false;
    if (!gPfFlight) return;
    if (pfF.gameOver) { pfRestartGame(); Serial.printf("[pf] touch down (%d,%d) [retry]\n", gx, gy); return; }
    gPfTouchDownMs = millis();
    gPfTouchDownGX = gx; gPfTouchDownGY = gy;
    if (gx < PF_W / 2) {
      gPfTouchZone = 1;
      gPfGunHeld = true;
      const unsigned long now = gPfTouchDownMs;
      const bool dbl = (gPfLeftLastTapMs != 0) && (now - gPfLeftLastTapMs <= 340UL) &&
                       (abs(gx - gPfLeftLastTapGX) <= 46) && (abs(gy - gPfLeftLastTapGY) <= 46);
      if (dbl) {
        gPfLeftLastTapMs = 0;
        Serial.printf("[pf] double-tap left (%d,%d) -> missile\n", gx, gy);
        pfTryLaunchMissile();
      } else {
        gPfLeftLastTapMs = now; gPfLeftLastTapGX = gx; gPfLeftLastTapGY = gy;
      }
      Serial.printf("[pf] touch down (%d,%d) [gun left]\n", gx, gy);
    } else {
      gPfTouchZone = 2;
      Serial.printf("[pf] touch down (%d,%d) [right gesture]\n", gx, gy);
    }
    return;
  }
  gPfTouchActive = true;
  pfControlsPress();
  pfControlsPoint((float)gPfTouchGX, (float)gPfTouchGY);
  Serial.printf("[pf] touch down (%d,%d)\n", gx, gy);
}
static void pfOnTouchMove(int gx, int gy) {
  if (gx < 0) gx = 0; else if (gx >= PF_W) gx = PF_W - 1;
  if (gy < 0) gy = 0; else if (gy >= PF_H) gy = PF_H - 1;
  if (gPfImuOn) {
    if (gPfTDown && gPfTouchZone == 2 && !gPfRightGestureUsed && !gPfRightSwiped && gPfFlight && !pfF.gameOver) {
      const int ddx = gx - gPfTouchDownGX;
      const int ddy = gy - gPfTouchDownGY;   // 向上为负
      const unsigned long held = millis() - gPfTouchDownMs;
      if (ddy <= -24 && (-ddy) * 4 >= (ddx < 0 ? -ddx : ddx) * 5 && held <= 800UL) {
        gPfRightSwiped = true; gPfRightGestureUsed = true; gPfBoostHeld = false;
        Serial.printf("[pf] swipe up right dx=%d dy=%d ms=%lu -> loop\n", ddx, ddy, (unsigned long)held);
        pfTryLoop();
      }
    }
    return;
  }
  gPfTouchGX = (int16_t)gx;
  gPfTouchGY = (int16_t)gy;
  pfControlsPoint((float)gPfTouchGX, (float)gPfTouchGY);
}
static void pfOnTouchUp() {
  if (!gPfTDown) return;
  gPfTDown = false;
  if (gPfImuOn) {
    const uint8_t zone = gPfTouchZone;
    const unsigned long held = millis() - gPfTouchDownMs;
    gPfGunHeld = false;
    gPfBoostHeld = false;
    gPfTouchZone = 0;
    gPfTouchActive = false;
    if (zone == 2 && !gPfRightGestureUsed && !gPfRightSwiped && gPfFlight && !pfF.gameOver && held < PF_BOOST_HOLD_MS) {
      Serial.printf("[pf] tap right (%lu ms) -> dodge\n", (unsigned long)held);
      pfTryDodge();
    } else if (zone == 2 && gPfRightGestureUsed) {
      Serial.println("[pf] right gesture release");
    } else if (zone == 2) {
      Serial.printf("[pf] right hold release (%lu ms boost)\n", (unsigned long)held);
    }
    gPfRightGestureUsed = false; gPfRightSwiped = false;
    Serial.println("[pf] touch up");
    return;
  }
  gPfTouchActive = false;
  pfReleasePointer(false);
  Serial.println("[pf] touch up");
}
static void pfTouchPollHardware(unsigned long now) {
  static unsigned long lastPoll = 0;
  if (now - lastPoll < 8UL) return;
  lastPoll = now;
  if (gPfSimDown) return;
  if (!touchOK) return;
  if (touchSwallowUntilRelease) {
    int16_t sx[2] = {0}, sy[2] = {0};
    touchIrq = false;
    if (touch.getPoint(sx, sy, 1) == 0) touchSwallowUntilRelease = false;
    return;
  }
  if (!gPfTDown) touchHealthTick(now);
  int16_t x[2] = {0}, y[2] = {0};
  touchIrq = false;
  const uint8_t n = touch.getPoint(x, y, 1);
  if (n > 0) {
    panelPointToLogical(x[0], y[0]);
    lastUserAt = now;
    gPfTLastSeen = now;
    gPfTMiss = 0;
    int gx = ((int)x[0] * PF_W) / 466;
    int gy = ((int)y[0] * PF_H) / 466;
    if (gx < 0) gx = 0; else if (gx >= PF_W) gx = PF_W - 1;
    if (gy < 0) gy = 0; else if (gy >= PF_H) gy = PF_H - 1;
    if (!gPfTDown) pfOnTouchDown(gx, gy);
    else if (gx != gPfTouchGX || gy != gPfTouchGY) pfOnTouchMove(gx, gy);
  } else if (gPfTDown) {
    if (++gPfTMiss >= 3 && now - gPfTLastSeen >= 25UL) {
      gPfTMiss = 0;
      pfOnTouchUp();
    }
  }
}

static bool pfPowerTapEvent(uint32_t now) {
  if (sPfPwrTapPending && (uint32_t)(now - sPfPwrTapAt) <= 450UL) {
    sPfPwrTapPending = false;
    return true;
  }
  sPfPwrTapPending = true;
  sPfPwrTapAt = now;
  return false;
}
static void pfPowerPoll() {
#ifdef BOARD_ROUND_DISPLAY
  const uint32_t now = millis();
  const bool down = digitalRead(BOARD_POWER_KEY_PIN) == LOW;
  if (down && !sPfPwrPrev) sPfPwrDownAt = now;
  if (!down && sPfPwrPrev) {
    const uint32_t dur = now - sPfPwrDownAt;
    if (dur >= KEY_TAP_MIN_MS && dur <= 600UL) {
      if (pfPowerTapEvent(now)) {
        Serial.println("[pf] power double-click -> exit");
        sPfPwrPrev = false;
        pixelFlightExit();
        return;
      }
    } else if (dur > 600UL) {
      sPfPwrTapPending = false;
    }
  }
  if (sPfPwrTapPending && (uint32_t)(now - sPfPwrTapAt) > 450UL) {
    sPfPwrTapPending = false;
    pfCycleView();
  }
  sPfPwrPrev = down;
#endif
}

void pixelFlightDebugTouch(int x, int y, int down) {
  if (!gPfActive || !gPfFlight) return;
  int gx = (x * PF_W) / 466;
  int gy = (y * PF_H) / 466;
  if (gx < 0) gx = 0; else if (gx >= PF_W) gx = PF_W - 1;
  if (gy < 0) gy = 0; else if (gy >= PF_H) gy = PF_H - 1;
  if (down) {
    gPfSimDown = true;
    if (!gPfTDown) {
      lastUserAt = millis();
      gPfTLastSeen = lastUserAt;
      gPfTMiss = 0;
      pfOnTouchDown(gx, gy);
    } else {
      pfOnTouchMove(gx, gy);
    }
  } else {
    gPfSimDown = false;
    if (gPfTDown) {
      pfOnTouchUp();
      Serial.println("[pf] dbg touch up");
    }
  }
}
void pixelFlightDebugTouchMove(int x, int y) {
  if (!gPfActive || !gPfFlight || !gPfTDown) return;
  int gx = (x * PF_W) / 466;
  int gy = (y * PF_H) / 466;
  if (gx < 0) gx = 0; else if (gx >= PF_W) gx = PF_W - 1;
  if (gy < 0) gy = 0; else if (gy >= PF_H) gy = PF_H - 1;
  pfOnTouchMove(gx, gy);
}
void pixelFlightDebugPowerTap() {
  if (!gPfActive) return;
  if (pfPowerTapEvent(millis())) {
    Serial.println("[pf] dbg power double-click -> exit");
    pixelFlightExit();
  } else {
    Serial.println("[pf] dbg power tap 1/2");
  }
}
void pixelFlightDebugView(int view) {
  if (!gPfFlight) return;
  if (view < 0) { pfCycleView(); return; }
  if (view > 2) view = 2;
  if (view != pfF.view) pfAudioPushEv(PF_AUD_EV_VIEW);
  pfF.view = view;
  pfF.hintTime = 0.0f;
  Serial.printf("[pf] view=%d\n", pfF.view);
}
void pixelFlightDebugDay(int day) {
  if (!gPfFlight) return;
  pfF.day = ((day % 3) + 3) % 3;
  Serial.printf("[pf] day=%d\n", pfF.day);
}
void pixelFlightDebugWing(int wing) {
  if (!gPfFlight) return;
  pfSetWingmen(wing);
  Serial.printf("[pf] jets=%d\n", pfF.count);
}
void pixelFlightDebugStunt() {
  if (!gPfFlight) return;
  pfRoll();
  Serial.printf("[pf] stunt=%.2f\n", pfF.jets[0].stunt);
}
void pixelFlightDebugImuGrav(float ax, float ay, float az) {
  if (!gPfFlight) return;
  gPfImuDbgEn = true;
  gPfImuDbgAx = ax; gPfImuDbgAy = ay; gPfImuDbgAz = az;
  gPfImuAutoHas = false; gPfImuAutoMs = 0;
  gPfImuLastMs = 0;
  Serial.printf("[pf] imu dbg grav=(%.2f,%.2f,%.2f)\n", ax, ay, az);
}
void pixelFlightDebugImuCal() {
  if (!gPfFlight) return;
  int r = pfImuCalibrateNow();
  if (r == 1) Serial.printf("[pf] imu cal ok zeroAng=%.1f zeroPitch=%.1f\n",
                            gPfImuZeroAng * (180.0f / PF_PI), gPfImuZeroPitch * (180.0f / PF_PI));
  else if (r == -1) Serial.println("[pf] imu cal reject: hold upright");
  else Serial.println("[pf] imu cal fail");
}
void pixelFlightDebugImuClr() {
  gPfImuCalOk = false;
  gPfImuDbgEn = false;
  gPfImuAutoHas = false; gPfImuAutoMs = 0;
  gPfImuBankDeg = 0.0f; gPfImuPitchDeg = 0.0f;
  gPfImuLastMs = 0;
  if (gPfFlight) { pfF.imuTurn = 0.0f; pfF.imuPitch = 0.0f; }
  Serial.println("[pf] imu clr");
}
void pixelFlightDebugImuOn(int on) {
  gPfImuOn = on != 0;
  gPfGunHeld = false;
  gPfTouchZone = 0;
  if (gPfFlight) { pfF.imuTurn = 0.0f; pfF.imuPitch = 0.0f; }
  Serial.printf("[pf] imu on=%d\n", (int)gPfImuOn);
}
void pixelFlightDebugHit() {
  if (!gPfFlight) return;
  bool ok = pfDamagePlayer();
  Serial.printf("[pf] dbg hit applied=%d hp=%d\n", (int)ok, pfF.hp);
}
void pixelFlightDebugKill() {
  if (!gPfFlight) return;
  int idx = -1;
  if (pfF.lockTarget >= 0 && pfF.foes[pfF.lockTarget].alive) idx = pfF.lockTarget;
  else {
    float bd = 1e9f;
    const PfJet &pj = pfF.jets[0];
    for (int i = 0; i < PF_FOE_MAX; i++) {
      if (!pfF.foes[i].alive) continue;
      float dx = pfF.foes[i].pos[0] - pj.pos[0], dy = pfF.foes[i].pos[1] - pj.pos[1];
      float d2 = dx * dx + dy * dy;
      if (d2 < bd) { bd = d2; idx = i; }
    }
  }
  if (idx < 0) { Serial.println("[pf] dbg kill: no foe"); return; }
  pfKillFoe(idx);
  Serial.printf("[pf] dbg kill foe=%d K=%d score=%d left=%d\n", idx, pfF.kills, pfF.score, pfAliveFoes());
}
static void pfDebugFoePlace(float dist, float relDeg, bool hold, bool sameHeading) {
  if (!gPfFlight) return;
  int idx = -1;
  for (int i = 0; i < PF_FOE_MAX; i++) if (pfF.foes[i].alive) { idx = i; break; }
  if (idx < 0) {
    pfSpawnFoe();
    for (int i = 0; i < PF_FOE_MAX; i++) if (pfF.foes[i].alive) { idx = i; break; }
  }
  if (idx < 0) { Serial.println("[pf] dbg foe: none"); return; }
  if (dist < 20.0f) dist = 20.0f;
  if (dist > 300.0f) dist = 300.0f;
  const float rel = pfClamp(relDeg, -180.0f, 180.0f) * (PF_PI / 180.0f);
  const PfJet &pj = pfF.jets[0];
  // 其它敌机移到远处并悬停/失效，保证调试目标/绿锁/机炮瞄准/边缘方位点确定性
  for (int i = 0; i < PF_FOE_MAX; i++) {
    if (i == idx || !pfF.foes[i].alive) continue;
    pfF.foes[i].pos[0] += 4000.0f;
    pfF.foes[i].pos[1] += 4000.0f;
    pfF.foes[i].pos[2] = 250.0f;
    pfF.foes[i].speed = 0.0f;
    pfF.foes[i].fireCd = 99.0f;
    pfF.foes[i].mslCd = 99.0f; pfF.foes[i].mslAim = 0.0f;
    pfF.foes[i].dbgHeld = 1;
  }
  PfFoe &f = pfF.foes[idx];
  const float yawA = pj.yaw + rel;
  f.pos[0] = pj.pos[0] + sinf(yawA) * dist;
  f.pos[1] = pj.pos[1] - cosf(yawA) * dist;
  f.pos[2] = pj.pos[2];
  f.yaw = pfWrapPi(sameHeading ? yawA : (yawA + PF_PI));
  f.roll = 0.0f; f.pitch = 0.0f; f.phase = 0; f.breakT = 0.0f;
  f.hp = f.maxHp; f.fireCd = 2.5f;
  f.dbgHeld = hold ? 1 : 0;
  f.mslCd = hold ? 99.0f : 2.2f;
  f.mslAim = 0.0f;
  if (hold) {
    f.speed = 0.0f;   // 调试目标悬停，便于确定性测试机炮/锁定/导弹/边缘方位点
  } else {
    if (f.speedBase < 1.0f) f.speedBase = pfFoeSpeed(pfF.level) + (f.kind == 1 ? 8.0f : 0.0f);
    if (f.speedBase > 104.0f) f.speedBase = 104.0f;
    f.speed = f.speedBase;
    f.breakDir = (f.breakDir >= 0.0f) ? 1.0f : -1.0f;
    f.age = 0.0f;
  }
  f.alive = 1;
  pfF.lockTarget = -1;
  pfF.lockProg = 0.0f;
  pfF.lockFullT = 0.0f;
  pfF.lockFired = 0;
  Serial.printf("[pf] dbg foe at idx=%d dist=%.0f rel=%.0f hold=%d speed=%.0f\n", idx, dist, relDeg, (int)hold, f.speed);
}
void pixelFlightDebugFoeAt(float dist, float relDeg) { pfDebugFoePlace(dist, relDeg, true, false); }
void pixelFlightDebugFoeAI(float dist, float relDeg) { pfDebugFoePlace(dist, relDeg, false, false); }
void pixelFlightDebugFoeChase(float dist) { pfDebugFoePlace(dist, 0.0f, false, true); }
void pixelFlightDebugEnemyMissile() {
  if (!gPfFlight) return;
  int idx = -1;
  for (int i = 0; i < PF_FOE_MAX; i++) if (pfF.foes[i].alive) { idx = i; break; }
  if (idx < 0) { pfSpawnFoe(); for (int i = 0; i < PF_FOE_MAX; i++) if (pfF.foes[i].alive) { idx = i; break; } }
  if (idx < 0) return;
  PfFoe &f = pfF.foes[idx];
  f.mslCd = 0.0f; f.mslAim = 0.45f; f.dbgHeld = 1; f.speed = 0.0f;
  Serial.printf("[pf] dbg emsl arm idx=%d mslAim=%.2f\\n", idx, f.mslAim);
}
void pixelFlightDebugFoeDump() {
  if (!gPfFlight) return;
  const PfJet &pj = pfF.jets[0];
  for (int i = 0; i < PF_FOE_MAX; i++) {
    const PfFoe &f = pfF.foes[i];
    if (!f.alive) continue;
    const float dx = f.pos[0] - pj.pos[0], dy = f.pos[1] - pj.pos[1], dz = f.pos[2] - pj.pos[2];
    const float d = sqrtf(dx * dx + dy * dy + dz * dz);
    Serial.printf("PFFOE i=%d kind=%d phase=%d dist=%.1f speed=%.1f base=%.1f yaw=%.2f pitch=%.2f mslAim=%.2f mslCd=%.2f dbg=%d alt=%.0f\n",
                  i, (int)f.kind, (int)f.phase, d, f.speed, f.speedBase, f.yaw, f.pitch, f.mslAim, f.mslCd, (int)f.dbgHeld, f.pos[2]);
  }
}
void pixelFlightDebugFoeFront(float dist) { pixelFlightDebugFoeAt(dist, 0.0f); }
void pixelFlightDebugSpawn() {
  if (!gPfFlight) return;
  bool ok = pfSpawnFoe();
  Serial.printf("[pf] dbg spawn ok=%d foes=%d/%d seq=%d\n", (int)ok, pfAliveFoes(), pfFoeCap(), pfF.spawnSeq);
}
void pixelFlightDebugRestart() {
  if (!gPfFlight) return;
  pfRestartGame();
}

static void pfFreeBuffers(bool keepView) {
  if (gPfFlight) { free(gPfFlight); gPfFlight = nullptr; }
  if (pfFb) { free(pfFb); pfFb = nullptr; }
  if (pfZ) { free(pfZ); pfZ = nullptr; }
  if (pfCov) { free(pfCov); pfCov = nullptr; }
  if (pfLevels) { free(pfLevels); pfLevels = nullptr; }
  if (pfMats) { free(pfMats); pfMats = nullptr; }
  if (pfClouds) { free(pfClouds); pfClouds = nullptr; }
  if (pfNoise) { free(pfNoise); pfNoise = nullptr; }
  if (pfRollTmp) { free(pfRollTmp); pfRollTmp = nullptr; }
  if (!keepView && pfViewMem) { free(pfViewMem); pfViewMem = nullptr; }
}

static void pfInitOnce() {
  pfFreeBuffers(true);
  gPfFlight = (PfFlight *)ps_malloc(sizeof(PfFlight));
  pfFb = (uint16_t *)ps_malloc((size_t)PF_W * PF_H * 2);
  pfZ = (int16_t *)ps_malloc(sizeof(int16_t) * (size_t)PF_W * PF_H);
  pfCov = (uint8_t *)ps_malloc((size_t)PF_W * PF_H);
  // perf: small world lookup tables (9.25KB total) go to internal SRAM when available to
  // avoid PSRAM cache misses in the per-column terrain loop; PSRAM fallback keeps it working.
  pfLevels = (uint8_t *)heap_caps_malloc((size_t)PF_WORLD_SIDE * PF_WORLD_SIDE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!pfLevels) pfLevels = (uint8_t *)ps_malloc((size_t)PF_WORLD_SIDE * PF_WORLD_SIDE);
  pfMats = (uint8_t *)heap_caps_malloc((size_t)PF_WORLD_SIDE * PF_WORLD_SIDE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!pfMats) pfMats = (uint8_t *)ps_malloc((size_t)PF_WORLD_SIDE * PF_WORLD_SIDE);
  pfClouds = (uint8_t *)heap_caps_malloc((size_t)PF_CLOUD_SIDE * PF_CLOUD_SIDE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!pfClouds) pfClouds = (uint8_t *)ps_malloc((size_t)PF_CLOUD_SIDE * PF_CLOUD_SIDE);
  pfNoise = (uint8_t *)heap_caps_malloc((size_t)PF_NOISE_SIDE * PF_NOISE_SIDE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!pfNoise) pfNoise = (uint8_t *)ps_malloc((size_t)PF_NOISE_SIDE * PF_NOISE_SIDE);
  pfRollTmp = (uint16_t *)ps_malloc((size_t)PF_W * PF_H * 2);
  if (!gPfFlight || !pfFb || !pfZ || !pfCov || !pfLevels || !pfMats || !pfClouds || !pfNoise || !pfRollTmp) {
    Serial.printf("[pf] alloc failed heap_int=%u psram=%u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    pfFreeBuffers(false);
    gPfActive = false;
    gPfNeedInit = false;
    drawWaiting(bleConnected ? WAIT_READY : WAIT_NOLINK);
    return;
  }
  memset(pfFb, 0, (size_t)PF_W * PF_H * 2);
  memset(pfZ, 0, sizeof(int16_t) * (size_t)PF_W * PF_H);
  memset(pfCov, 0, (size_t)PF_W * PF_H);
  pfCovAny = false;
  pfCovMinX = pfCovMinY = 0; pfCovMaxX = pfCovMaxY = -1;
  gfx->fillScreen(C_BLACK);
  flushSync();
  if (!pfWorldInit()) {
    Serial.println("[pf] world init failed");
    pfFreeBuffers(false);
    gPfActive = false;
    gPfNeedInit = false;
    page = 0; onWaitScreen = true;
    drawWaiting(bleConnected ? WAIT_READY : WAIT_NOLINK);
    needFlush = true;
    return;
  }
  // 每次进入重新标零 IMU（竖直稳定 0.48s 自动标零）/ 重置动作键 / 生成敌机模型与调色板
  gPfImuOn = true;
  gPfImuCalOk = false;
  gPfImuZeroAng = 0.0f; gPfImuZeroPitch = 0.0f;
  gPfImuBankDeg = 0.0f; gPfImuPitchDeg = 0.0f;
  gPfImuDbgEn = false;
  gPfImuDbgAx = 0.0f; gPfImuDbgAy = 9.8f; gPfImuDbgAz = 0.0f;
  gPfImuLastMs = 0; gPfImuAutoMs = 0; gPfImuAutoHas = false;
  pfInputReset();
  pfBuildFoeModel();
  pfFlightInit();
  pfFrames = 0; pfLastRenderUs = 0; pfLastPushUs = 0; pfFps = 0.0f;
  pfFpsFrames = 0; pfFpsAt = millis();
  pfNextFrameUs = micros();
  pfLastAdvanceUs = pfNextFrameUs;
  gPfTDown = false; gPfSimDown = false; gPfTouchActive = false; gPfTMiss = 0; gPfTLastSeen = 0;
  sPfPwrPrev = false; sPfPwrTapPending = false; sPfPwrDownAt = 0; sPfPwrTapAt = 0;
  brightnessDimmed = false;
  boardBrightness(brightnessForcedValue() > 0 ? brightnessForcedValue() : userBrightness);
  pfAudioEngineStart();   // 进入游戏后启动 48k 音效通道（beep 任务独占 I2S；退出时 pfAudioEngineStop）
  Serial.printf("[pf] init ok world=64x64 seed=7 day=%d imu=%d foeVox=%d heap int=%u psram=%u\n",
                pfF.day, (int)hdImuOK, pfFoeVoxCount,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

bool pixelFlightActive() { return gPfActive; }

void pixelFlightStart() {
  if (gPfActive) return;
  if (page != 0 || !onWaitScreen || inNav || cruiseOn || sliding || fxOn || callOn || pairOn) {
    Serial.printf("[pf] start ignored (not on standby) page=%d wait=%d nav=%d cruise=%d slide=%d fx=%d call=%d pair=%d\n",
                  page, (int)onWaitScreen, (int)inNav, (int)cruiseOn, (int)sliding, (int)fxOn, (int)callOn, (int)pairOn);
    return;
  }
  if (uiLocked) { Serial.println("[pf] start ignored (locked)"); return; }
  gPfActive = true;
  gPfNeedInit = true;
  gPfTDown = false; gPfSimDown = false; gPfTouchActive = false; gPfTMiss = 0; gPfTLastSeen = 0;
  pfInputReset();
  sPfPwrPrev = false; sPfPwrTapPending = false; sPfPwrDownAt = 0; sPfPwrTapAt = 0;
  lastUserAt = millis();
  bgmRequestStop();
  Serial.printf("[pf] start requested (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void pixelFlightExit() {
  if (!gPfActive && !pfFb && !pfZ && !pfViewMem) return;
  const bool wasDown = gPfTDown || gPfSimDown;
  gPfActive = false;
  gPfNeedInit = false;
  pfInputReset();
  gPfTDown = false; gPfSimDown = false; gPfTouchActive = false; gPfTMiss = 0;
  pfAudioEngineStop();   // 请求音频任务淡出并释放 I2S/PA
  pfFreeBuffers(false);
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
  Serial.printf("[pf] exit -> standby (heap int=%u psram=%u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

void pixelFlightLoop() {
  if (!gPfActive) return;
  if (gPfNeedInit) {
    gPfNeedInit = false;
    pfInitOnce();
    if (!gPfActive) return;
  }
  if (powerConfirmActive() || powerConfirmLongPressTick(millis())) {
    const bool still = powerConfirmTouchTick(millis());
    if (!still) {
      pfInputReset();
      gPfTDown = false; gPfSimDown = false; gPfTouchActive = false; gPfTMiss = 0;
      pfNextFrameUs = micros();
      pfLastAdvanceUs = pfNextFrameUs;
      pfFpsFrames = 0; pfFpsAt = millis();
      delay(1);
      return;
    }
    if (powerConfirmNeedsRedraw()) {
      pfPresent();
      powerConfirmClearDirty();
    }
    delay(5);
    return;
  }
  pfPowerPoll();
  if (!gPfActive) return;
  const uint32_t nowMs = millis();
  pfTouchPollHardware(nowMs);
  pfImuPoll(nowMs);
  if (!gPfActive) return;
  const uint32_t nowUs = micros();
  if ((int32_t)(nowUs - pfNextFrameUs) >= 0) {
    uint32_t dtMs = (uint32_t)((nowUs - pfLastAdvanceUs) / 1000UL);
    pfLastAdvanceUs = nowUs;
    pfAdvanceFlight(dtMs);
    const uint32_t tr0 = micros();
    pfRenderFrame();
    const uint32_t tr1 = micros();
    pfLastRenderUs = tr1 - tr0;
    pfPresent();
    pfLastPushUs = micros() - tr1;
    pfFrames++;
    pfFpsFrames++;
    if (nowMs - pfFpsAt >= 1000UL) {
      pfFps = (float)pfFpsFrames * 1000.0f / (float)(nowMs - pfFpsAt);
      pfFpsFrames = 0; pfFpsAt = nowMs;
    }
    pfNextFrameUs += PF_FRAME_US;
    if ((int32_t)(nowUs - pfNextFrameUs) > 80000) pfNextFrameUs = nowUs + PF_FRAME_US;
  }
  const int32_t remain = (int32_t)(pfNextFrameUs - micros());
  if (remain > 1000) delay(1);
  else if (remain > 0) delayMicroseconds(200);
}
