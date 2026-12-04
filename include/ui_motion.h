#pragma once
#include <stdint.h>

namespace UiMotion {
static constexpr int full = 256;
static constexpr uint32_t frameMs = 20;

constexpr int clamp(int value) {
  return value < 0 ? 0 : value > full ? full : value;
}

constexpr int ease(uint32_t elapsed, uint32_t duration) {
  if (elapsed >= duration) return full;
  const int t = (elapsed * full + duration / 2) / duration;
  return (t * t * (3 * full - 2 * t) + full * full / 2) / (full * full);
}

constexpr uint16_t blend(uint16_t from, uint16_t to, int amount) {
  const int remaining = full - amount;
  const int r = ((from >> 11) * remaining + (to >> 11) * amount + 128) >> 8;
  const int g = (((from >> 5) & 63) * remaining + ((to >> 5) & 63) * amount + 128) >> 8;
  const int b = ((from & 31) * remaining + (to & 31) * amount + 128) >> 8;
  return (r << 11) | (g << 5) | b;
}

template <typename Display>
static void fadeIn(Display& display, uint16_t* image, int amount) {
  uint16_t row[320];
  for (int y = 0; y < 240; ++y) {
    for (int x = 0; x < 320; ++x) row[x] = y*256 < amount*240 ? image[y * 320 + x] : 0;
    display.drawRGBBitmap(0, y, row, 320, 1);
  }
}

template <typename Display>
static void slideUp(Display& display, uint16_t* from, uint16_t* to, int amount) {
  const int incoming = 240 * amount / full;
  if (incoming < 240) display.drawRGBBitmap(0, 0, from + 320 * incoming, 320, 240 - incoming);
  if (incoming) display.drawRGBBitmap(0, 240 - incoming, to, 320, incoming);
}
}
