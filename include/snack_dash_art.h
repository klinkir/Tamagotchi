#pragma once

// Snack Dash look: one palette block and a few primitives shared by the game and the menu
// cover. Restyle the game by editing the palette below; the renderer uses nothing else.
namespace SnackDashUI {
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3);
}

// ---- Palette (muted, minimal) ----------------------------------------------------------
constexpr uint16_t bg        = rgb(24, 26, 30);    // Screen background.
constexpr uint16_t cellFill  = rgb(34, 37, 43);    // Empty cell.
constexpr uint16_t cellLine  = rgb(66, 70, 79);    // Cell outline.
constexpr uint16_t cellGlow  = rgb(58, 63, 74);    // Cell flash when the cube lands.
constexpr uint16_t cubeColor = rgb(226, 222, 210); // The player.
constexpr uint16_t trail     = rgb(84, 87, 94);    // Motion trail behind the cube.
constexpr uint16_t enemy     = rgb(204, 118, 100); // "+" target.
constexpr uint16_t gold      = rgb(214, 182, 106); // Golden "+" (3 points).
constexpr uint16_t text      = rgb(214, 210, 200);
constexpr uint16_t dim       = rgb(112, 116, 124);
constexpr uint16_t accent    = enemy;              // Last seconds, multiplier, new best.
constexpr uint16_t barBack   = rgb(42, 45, 52);
constexpr uint16_t panelFill = rgb(32, 35, 41);
constexpr uint16_t panelLine = rgb(84, 88, 98);

// ---- Layout ----------------------------------------------------------------------------
constexpr int cellSize = 60, cellGap = 10, pitch = cellSize + cellGap;
constexpr int margin = 18;                                   // Room for squash and debris.
constexpr int canvasW = 3 * pitch - cellGap + 2 * margin;    // 236
constexpr int canvasH = 2 * pitch - cellGap + 2 * margin;    // 166
constexpr int canvasX = (320 - canvasW) / 2, canvasY = 44;
constexpr int barX = 20, barY = 228, barW = 280, barH = 4;
constexpr int cubeSize = 30;

template<class D> static void lettering(D& d, int x, int y, const char* s, int scale,
                                        uint16_t fg, uint16_t back) {
  d.setTextSize(scale);
  d.setTextColor(fg, back);
  d.setCursor(x, y);
  d.print(s);
}

// Blend two RGB565 colours, t = 0..256.
static uint16_t mix(uint16_t a, uint16_t b, int t) {
  if (t <= 0) return a;
  if (t >= 256) return b;
  const int r = ((a >> 11) * (256 - t) + (b >> 11) * t) >> 8;
  const int g = (((a >> 5) & 63) * (256 - t) + ((b >> 5) & 63) * t) >> 8;
  const int bl = ((a & 31) * (256 - t) + (b & 31) * t) >> 8;
  return uint16_t((r << 11) | (g << 5) | bl);
}

template<class D> static void cellShape(D& d, int x, int y, int s, uint16_t fill) {
  d.fillRoundRect(x, y, s, s, 7, fill);
  d.drawRoundRect(x, y, s, s, 7, cellLine);
}
// Cube centred on (cx, cy), w x h after squash and stretch.
template<class D> static void cube(D& d, int cx, int cy, int w, int h, uint16_t c) {
  d.fillRoundRect(cx - w / 2, cy - h / 2, w, h, w < 12 || h < 12 ? 2 : 4, c);
}
// "+" centred on (cx, cy): arm half-length len, bar thickness th.
template<class D> static void plus(D& d, int cx, int cy, int len, int th, uint16_t c) {
  if (len <= 0 || th <= 0) return;
  d.fillRect(cx - len, cy - th / 2, 2 * len + 1, th, c);
  d.fillRect(cx - th / 2, cy - len, th, 2 * len + 1, c);
}

// Hand-set 5x7 letters for the cover title.
template<class D> static void wordmark(D& d, int x, int y, const char* word, int s, uint16_t color) {
  static const char letters[] = "SNACKDH";
  static const uint8_t glyphs[][7] = {
    {15,16,16,14,1,1,30}, {17,25,25,21,19,19,17}, {14,17,17,31,17,17,17},
    {15,16,16,16,16,16,15}, {17,18,20,24,20,18,17}, {30,17,17,17,17,17,30},
    {17,17,17,31,17,17,17}
  };
  for (; *word; ++word, x += 6 * s) {
    const char* at = strchr(letters, *word);
    if (!at) continue;
    for (int row = 0; row < 7; ++row)
      for (int col = 0; col < 5; ++col)
        if (glyphs[at - letters][row] & (16 >> col))
          d.fillRect(x + col * s, y + row * s, s, s, color);
  }
}

// 272x204 games-menu cover: title on the left, the five-cell board on the right.
template<class D> static void drawCover(D& d) {
  d.fillScreen(bg);
  wordmark(d, 18, 40, "SNACK", 4, text);
  wordmark(d, 18, 80, "DASH", 4, enemy);
  lettering(d, 20, 128, "HIT THE +", 1, dim, bg);
  lettering(d, 20, 142, "60 SECONDS", 1, dim, bg);
  const int s = 34, p = 40, ox = 150, oy = 58;
  for (int i = 0; i < 6; ++i) {
    if (!SnackDash::cellAt(i)) continue;
    cellShape(d, ox + i % 3 * p, oy + i / 3 * p, s, cellFill);
  }
  cube(d, ox + 1 * p + s / 2, oy + 1 * p + s / 2, 18, 18, cubeColor);
  plus(d, ox + 2 * p + s / 2, oy + s / 2, 8, 4, enemy);
  // Trail from the left cell toward the cube.
  for (int k = 1; k <= 3; ++k) d.fillRoundRect(ox + s / 2 + 8 * k - 4 + 4, oy + p + s / 2 - (5 - k), 2 * (5 - k), 2 * (5 - k), 2, trail);
  d.drawFastHLine(18, 176, 236, cellLine);
  lettering(d, 18, 184, "D-PAD: HOP", 1, dim, bg);
}
}
