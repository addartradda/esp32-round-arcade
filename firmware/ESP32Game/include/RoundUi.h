#pragma once
// Shared round-display UI helpers: RGB565 palette math, 5x7 pixel font and rounded rectangles.
#include <stdint.h>
#include <string.h>

static inline uint16_t ruiRgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r >> 3) << 11) | ((uint16_t)(g >> 2) << 5) | (uint16_t)(b >> 3));
}

static inline uint16_t ruiDim(uint16_t c, uint8_t num, uint8_t den) {
  if (den == 0) return c;
  uint16_t r = (uint16_t)((c >> 11) & 0x1F);
  uint16_t g = (uint16_t)((c >> 5) & 0x3F);
  uint16_t b = (uint16_t)(c & 0x1F);
  r = (uint16_t)((r * num) / den);
  g = (uint16_t)((g * num) / den);
  b = (uint16_t)((b * num) / den);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t ruiBlend(uint16_t a, uint16_t b, uint8_t t, uint8_t den) {
  if (den == 0) return a;
  uint16_t ar = (uint16_t)((a >> 11) & 0x1F), ag = (uint16_t)((a >> 5) & 0x3F), ab = (uint16_t)(a & 0x1F);
  uint16_t br = (uint16_t)((b >> 11) & 0x1F), bg = (uint16_t)((b >> 5) & 0x3F), bb = (uint16_t)(b & 0x1F);
  uint16_t inv = (uint16_t)(den - t);
  uint16_t r = (uint16_t)((ar * inv + br * t) / den);
  uint16_t g = (uint16_t)((ag * inv + bg * t) / den);
  uint16_t bl = (uint16_t)((ab * inv + bb * t) / den);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

static inline bool ruiInRoundRect(int x, int y, int x0, int y0, int x1, int y1, int r) {
  if (x < x0 || x > x1 || y < y0 || y > y1) return false;
  if (r <= 0) return true;
  int cx = x;
  int cy = y;
  if (x < x0 + r) cx = x0 + r;
  else if (x > x1 - r) cx = x1 - r;
  if (y < y0 + r) cy = y0 + r;
  else if (y > y1 - r) cy = y1 - r;
  const int dx = x - cx;
  const int dy = y - cy;
  return dx * dx + dy * dy <= r * r;
}

// 5x7 uppercase pixel font (bit 0 = leftmost column, 7 rows top to bottom).
static const uint8_t RUI_FONT57[59][7] = {
  {0,0,0,0,0,0,0},       // space
  {4,4,4,4,4,0,4},       // !
  {0,0,0,0,0,0,0},       // "
  {0,0,0,0,0,0,0},       // #
  {0,0,0,0,0,0,0},       // $
  {0,0,0,0,0,0,0},       // %
  {0,0,0,0,0,0,0},       // &
  {0,0,0,0,0,0,0},       // '
  {0,0,0,0,0,0,0},       // (
  {0,0,0,0,0,0,0},       // )
  {0,0,0,0,0,0,0},       // *
  {0,0,0,0,0,0,0},       // +
  {0,0,0,0,0,0,0},       // ,
  {0,0,0,31,0,0,0},      // -
  {0,0,0,0,0,6,6},       // .
  {16,16,8,4,2,1,1},     // /
  {14,17,25,21,19,17,14},// 0
  {4,6,4,4,4,4,14},      // 1
  {14,17,16,8,4,2,31},   // 2
  {15,16,16,14,16,16,15},// 3
  {8,12,10,9,31,8,8},    // 4
  {31,1,15,16,16,17,14}, // 5
  {14,1,1,15,17,17,14},  // 6
  {31,16,8,4,4,4,4},     // 7
  {14,17,17,14,17,17,14},// 8
  {14,17,17,30,16,16,14},// 9
  {0,4,4,0,4,4,0},       // :
  {0,0,0,0,0,0,0},       // ;
  {0,0,0,0,0,0,0},       // <
  {0,0,0,0,0,0,0},       // =
  {0,0,0,0,0,0,0},       // >
  {14,17,16,8,4,0,4},    // ?
  {0,0,0,0,0,0,0},       // @
  {14,17,17,31,17,17,17},// A
  {15,17,17,15,17,17,15},// B
  {14,17,1,1,1,17,14},   // C
  {15,17,17,17,17,17,15},// D
  {31,1,1,15,1,1,31},    // E
  {31,1,1,15,1,1,1},     // F
  {14,17,1,29,17,17,14}, // G
  {17,17,17,31,17,17,17},// H
  {14,4,4,4,4,4,14},     // I
  {28,8,8,8,8,9,6},      // J
  {17,9,5,3,5,9,17},     // K
  {1,1,1,1,1,1,31},      // L
  {17,27,21,21,17,17,17},// M
  {17,19,21,25,17,17,17},// N
  {14,17,17,17,17,17,14},// O
  {15,17,17,15,1,1,1},   // P
  {14,17,17,17,21,9,22}, // Q
  {15,17,17,15,5,9,17},  // R
  {30,1,1,14,16,16,15},  // S
  {31,4,4,4,4,4,4},      // T
  {17,17,17,17,17,17,14},// U
  {17,17,17,17,17,10,4}, // V
  {17,17,17,21,21,27,17},// W
  {17,17,10,4,10,17,17}, // X
  {17,17,10,4,4,4,4},    // Y
  {31,16,8,4,2,1,31},    // Z
};

static inline int ruiTextWidth(const char *s, int scale) {
  if (!s) return 0;
  int n = 0;
  while (*s++) n++;
  return n > 0 ? n * 6 * scale - scale : 0;
}

static inline bool ruiGlyphPixel(char ch, int col, int row) {
  if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
  unsigned idx = (unsigned char)ch;
  if (idx < 32) idx = 32;
  if (idx > 90) idx = 32;
  if (col < 0 || col >= 5 || row < 0 || row >= 7) return false;
  return ((RUI_FONT57[idx - 32][row] >> col) & 1) != 0;
}

// True when (x,y) lands on a lit pixel of a centered, top-left anchored text string.
static inline bool ruiTextPixel(int x, int y, const char *s, int scale, int cx, int topY) {
  if (!s || !*s || scale <= 0) return false;
  const int w = ruiTextWidth(s, scale);
  const int left = cx - w / 2;
  const int h = 7 * scale;
  if (x < left || y < topY || y >= topY + h) return false;
  const int lx = x - left;
  const int ly = y - topY;
  const int cell = 6 * scale;
  const int ci = lx / cell;
  const int n = (int)strlen(s);
  if (ci < 0 || ci >= n) return false;
  const int gx = (lx - ci * cell) / scale;
  const int gy = ly / scale;
  if (gx >= 5) return false;
  return ruiGlyphPixel(s[ci], gx, gy);
}
