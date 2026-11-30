#pragma once

#include <stdint.h>

namespace PourTimeClock {

constexpr int16_t FaceX = 267;
constexpr int16_t FaceY = 118;
constexpr int16_t FaceWidth = 19;
constexpr int16_t FaceHeight = 14;

// The archived bar background uses RGB565 0x18e3 on the clock face.
constexpr uint16_t FaceBackground = 0x18e3;
constexpr uint16_t DigitColor = 0xef7d;
constexpr int16_t LeftFootX = 260;
constexpr int16_t LeftFootY = 137;
constexpr char LeftFootPixels[][8] = {
  "....#+.",
  "...#++.",
  "..#++m.",
  ".#++m#.",
  "#m+m#..",
  "#+m#...",
  ".##....",
};
constexpr int DigitWidth = 7;
constexpr int DigitHeight = 11;
constexpr uint8_t DigitRows[10][DigitHeight] = {
  {0x1c, 0x3e, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x3e, 0x1c},  // 0
  {0x0c, 0x1c, 0x3c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x3f, 0x3f},  // 1
  {0x1c, 0x3e, 0x63, 0x03, 0x06, 0x0c, 0x18, 0x30, 0x60, 0x7f, 0x7f},  // 2
  {0x1c, 0x3e, 0x63, 0x03, 0x06, 0x0e, 0x06, 0x03, 0x63, 0x3e, 0x1c},  // 3
  {0x06, 0x0e, 0x1e, 0x36, 0x66, 0x66, 0x7f, 0x7f, 0x06, 0x06, 0x06},  // 4
  {0x7f, 0x7f, 0x60, 0x60, 0x7c, 0x3e, 0x03, 0x03, 0x63, 0x3e, 0x1c},  // 5
  {0x1e, 0x3e, 0x60, 0x60, 0x60, 0x7c, 0x66, 0x63, 0x63, 0x3e, 0x1c},  // 6
  {0x7f, 0x7f, 0x03, 0x06, 0x06, 0x0c, 0x0c, 0x18, 0x18, 0x30, 0x30},  // 7
  {0x1c, 0x3e, 0x63, 0x63, 0x36, 0x1c, 0x36, 0x63, 0x63, 0x3e, 0x1c},  // 8
  {0x1c, 0x3e, 0x63, 0x63, 0x33, 0x1f, 0x03, 0x03, 0x03, 0x3e, 0x3c},  // 9
};

// Draw this after the static bar background if the clock is baked into it.
template <typename Display>
void drawLeftFoot(Display& display, int16_t x = LeftFootX, int16_t y = LeftFootY) {
  for (const auto& row : LeftFootPixels) {
    for (int16_t column = 0; row[column]; ++column) {
      const char pixel = row[column];
      if (pixel == '.') continue;
      const uint16_t color = pixel == '#' ? FaceBackground
                                          : pixel == '+' ? DigitColor : 0x9cf3;
      display.drawPixel(x + column, y, color);
    }
    ++y;
  }
}

template <typename Display>
void draw(Display& display, int seconds, int16_t faceX = FaceX,
          int16_t faceY = FaceY, uint16_t background = FaceBackground,
          uint16_t ink = DigitColor) {
  if (seconds < 0) seconds = 0;
  if (seconds > 99) seconds = 99;
  uint16_t pixels[FaceWidth * FaceHeight];
  for (auto& pixel : pixels) pixel = background;

  const int digits[] = {seconds / 10, seconds % 10};
  for (int digit = 0; digit < 2; ++digit) {
    const int left = 2 + digit * (DigitWidth + 2);
    for (int row = 0; row < DigitHeight; ++row) {
      const uint8_t bits = DigitRows[digits[digit]][row];
      for (int column = 0; column < DigitWidth; ++column) {
        if (bits & (1 << (DigitWidth - 1 - column))) {
          pixels[(row + 1) * FaceWidth + left + column] = ink;
        }
      }
    }
  }
  display.drawRGBBitmap(faceX, faceY, pixels, FaceWidth, FaceHeight);
}

}  // namespace PourTimeClock
