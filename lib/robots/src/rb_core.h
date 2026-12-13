// Robot game ("Пробуждение", chapter I) — shared basics. Portable C++: the same code runs on
// the ESP32-P4 console and in the PC test build (desktop/robots).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>

namespace rb {

constexpr int SCREEN_W = 320, SCREEN_H = 240;
constexpr float DT = 1.0f / 60.0f;          // logic step; the screen is drawn every second step (30 fps)

// Buttons as the console has them. knob = AS5600 rotation during this step, radians, + = clockwise.
struct Buttons {
  bool left = false, right = false, up = false, down = false, a = false, b = false, menu = false;
  float knob = 0;
};

// Buttons plus edges, built once per logic step.
struct Pad {
  bool l = false, r = false, u = false, d = false, a = false, b = false;
  bool aDown = false, aUp = false, bDown = false, menuDown = false;
  float knob = 0;
  int dir() const { return (r ? 1 : 0) - (l ? 1 : 0); }
  bool any() const { return l || r || u || d || a || b; }
};

struct Vec2 { float x = 0, y = 0; };

inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float approach(float v, float t, float d) {
  if (v < t) { v += d; return v > t ? t : v; }
  v -= d; return v < t ? t : v;
}
inline int iround(float v) { return (int)floorf(v + 0.5f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth01(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }

// Tiny deterministic random generator (same sequence on PC and console).
struct Rng {
  uint32_t s = 0x1234567u;
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float range(float a, float b) { return a + (b - a) * (next() % 10000) / 10000.0f; }
};

// What the game needs from the machine it runs on.
struct Platform {
  virtual ~Platform() {}
  // Whole file into a buffer allocated with malloc (the console puts large ones in PSRAM).
  virtual bool readFile(const char* name, uint8_t** data, size_t* size) = 0;
  virtual bool saveWrite(const void* data, size_t size) = 0;
  virtual bool saveRead(void* data, size_t size) = 0;
  virtual void log(const char* line) = 0;    // playtest log, one line per event
};

}  // namespace rb
