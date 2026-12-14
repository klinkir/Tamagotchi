#pragma once
// The emulator's stand-in for include/p4_display.h: the same P4Display interface, but the
// frame the game draws into is shown by the window directly (no SPI, no dirty bands).
// Keep the public members in step with include/p4_display.h.
// The game-opening animation (game_open.h) is laid over the frame when the window reads it
// (emuFrame), as the board does band by band on the way to the panel.
#include <cstring>
#include <atomic>
#include "game_open.h"
class P4Display : public GFXcanvas16 {
 public:
  static constexpr int W = 320, H = 240, BAND = 16, BANDS = H / BAND;
  // Bands drawn while the opening is on: it gives way once the game has drawn them all.
  static void mark(int y0, int y1) {
    if (!GameOpen::busy()) return;
    if (y1 < y0) { int t = y0; y0 = y1; y1 = t; }
    if (y1 < 0 || y0 >= H) return;
    if (y0 < 0) y0 = 0;
    if (y1 >= H) y1 = H - 1;
    const int a = y0 / BAND, b = y1 / BAND;
    GameOpen::noteDrawn(((2u << b) - 1) & ~((1u << a) - 1));
  }
  // The frame with the opening laid over it; false when there is nothing to lay.
  static bool compose(const uint16_t* frame, uint16_t* out) {
    static GameOpen::Pose pose;
    if (!GameOpen::busy() || !GameOpen::pose(pose)) return false;
    for (int y = 0; y < H; y++) GameOpen::row(pose, y, frame + y * W, out + y * W);
    return true;
  }
  struct Style { int16_t x, y; uint16_t fg, bg; uint8_t sx, sy; };
  Style saveStyle() { return {cursor_x, cursor_y, textcolor, textbgcolor, textsize_x, textsize_y}; }
  void restoreStyle(Style s) { cursor_x = s.x; cursor_y = s.y; textcolor = s.fg; textbgcolor = s.bg; textsize_x = s.sx; textsize_y = s.sy; }
  bool ready = false;
  std::atomic<bool> panelOn{false};
  P4Display() : GFXcanvas16(320, 240, false) {
    buffer = (uint16_t*)calloc(W * H, 2);
    buffer_owned = true;
  }
  static uint16_t color565(uint8_t r, uint8_t g, uint8_t b) { return ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3); }
  void begin(uint32_t) {
    Serial.printf("Display frame in %s RAM, internal free %u\n", "internal", unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    ready = buffer != nullptr;
    panelOn = ready;
    GameOpen::available = ready;
  }
  void setRotation(uint8_t) {}
  void drawPixel(int16_t x, int16_t y, uint16_t c) override {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    buffer[y * W + x] = c;
    mark(y, y);
  }
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t c) override {
    if (y < 0 || y >= H || w <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > W) w = W - x;
    if (w <= 0) return;
    uint16_t* p = buffer + y * W + x;
    for (int i = 0; i < w; i++) p[i] = c;
    mark(y, y);
  }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t c) override {
    if (x < 0 || x >= W || h <= 0) return;
    if (y < 0) { h += y; y = 0; }
    if (y + h > H) h = H - y;
    if (h <= 0) return;
    uint16_t* p = buffer + y * W + x;
    for (int i = 0; i < h; i++) p[i * W] = c;
    mark(y, y + h - 1);
  }
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) override {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) { uint16_t* p = buffer + (y + j) * W + x; for (int i = 0; i < w; i++) p[i] = c; }
    mark(y, y + h - 1);
  }
  void fillScreen(uint16_t c) override { fillRect(0, 0, W, H, c); }
  void drawRGBBitmap(int16_t x, int16_t y, const uint16_t* p, int16_t w, int16_t h) {
    const int left = x < 0 ? -x : 0, right = x + w > W ? W - x : w;
    if (left >= right) return;
    for (int j = 0; j < h; j++) {
      if (y + j < 0 || y + j >= H) continue;
      memcpy(buffer + (y + j) * W + x + left, p + j * w + left, (right - left) * 2);
      mark(y + j, y + j);
    }
  }
  void drawRGBBitmap(int16_t x, int16_t y, uint16_t* p, int16_t w, int16_t h) { drawRGBBitmap(x, y, (const uint16_t*)p, w, h); }
  bool pending() const { return GameOpen::busy(); }   // The window shows the frame as it is drawn.
  bool flushBand() { return false; }
  void sleepPanel(bool sleep) { if (ready) panelOn = !sleep; }
  void copyFrame(uint16_t* dest) { memcpy(dest, buffer, W * H * 2); }
};
