#pragma once
#include <stdint.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <atomic>
#include "ui_motion.h"
#include "lift_opening_art.h"
#include "night_opening_art.h"

// The openings of the games. The menu stretches the game's cover over the whole screen
// (gamesMenuOpen in games_menu.h) and calls shut() with the game's style; the style then
// hides the cover and shows the game already running behind it.
// Everything here is laid over the frame on its way to the panel (P4Display::flushBand on
// the board, the window in the PC emulator), so a game needs no code of its own for this:
// it starts and draws as usual while its opening still covers the screen.
//
// Every style has two parts:
//   closing: plays over the cover right away (may be instant), then holds until the game
//            has drawn its whole first frame;
//   opening: plays over the game.
namespace GameOpen {
static constexpr int W = 320, H = 240, HALF = W / 2, BANDS = H / 16;
static constexpr uint32_t allBands = (1u << BANDS) - 1;
static constexpr uint32_t holdMs = 90;    // Covered at least this long after the game starts,
static constexpr uint32_t waitMs = 1500;  // and at most this long for its first full frame.

enum Style : uint8_t {
  Doors,  // The cover splits into two doors that swing away into the screen.
  Beer,   // Beer pours in and fills the screen over the cover, then drains off the game.
  Lift,   // An old lift's folding gate shuts from both sides over the cover, then folds away.
  Shutter,  // An iron roller shutter slams down over the cover, then rolls up off the game.
  styleCount
};
static constexpr uint32_t closeMs[styleCount] = {0, 560, 620, 600};
static constexpr uint32_t openMs[styleCount] = {620, 760, 820, 900};

enum State : uint8_t { Idle, Shut, Swing };
static std::atomic<uint8_t> state{Idle}, style{Doors};
static std::atomic<uint32_t> drawn{0}, shutAt{0}, swingAt{0};
static std::atomic<bool> available{false};  // Set by the display once its buffers exist.
static uint16_t* cover = nullptr;           // 320x240, reused for every game.

// The full-screen cover the opening starts from; the menu draws it, then calls shut().
static uint16_t* coverBuffer() {
  if (!cover) cover = static_cast<uint16_t*>(heap_caps_malloc(W * H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!cover) cover = static_cast<uint16_t*>(heap_caps_malloc(W * H * 2, MALLOC_CAP_8BIT));
  return cover;
}

static constexpr uint16_t rgb(int r, int g, int b) { return uint16_t(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3)); }


// Cover the screen with the cover; the opening plays once the game has drawn it all.
static void shut(Style s) {
  if (!available.load() || !cover) return;
  style = s;
  drawn = 0;
  shutAt = millis();
  state = Shut;
}

// The game left before the opening finished (or never started): show the frame as it is.
static void cancel() { state = Idle; }

static bool busy() { return state.load() != Idle; }

// The display reports the 16-row bands the game has drawn since shut().
static void noteDrawn(uint32_t bands) { if (bands) drawn.fetch_or(bands); }

// One moment of the opening, worked out once per frame and then used row by row.
struct Pose {
  uint8_t style = Doors, state = Idle;
  uint32_t at = 0;    // When it was worked out.
  // Doors: for every screen column, which cover column it shows and how much taller its
  // pixels are drawn there (perspective), plus the shading and the free edge.
  int16_t source[W];
  uint16_t scale[W];
  uint8_t shade[W];
  bool edge[W];
  // Beer: the top of the foam and its thickness in every column, the stream from the tap,
  // the bubbles, and what is above the surface (the cover while filling, then the game).
  int16_t top[W];
  uint8_t foam[W];
  int16_t streamLeft, streamRight;
  bool gameAbove;
  // Lift: the gate column every screen column shows (-1 = none: what is behind shows there),
  // and whether the game or the cover is behind the gate.
  int16_t liftColumn[W];
  // Shutter: where its bottom edge is on the screen.
  int16_t shutterEdge;
  bool gameBehind;
  static constexpr int bubbleCount = 30;
  struct Bubble { int16_t x, y; int8_t r; } bubbles[bubbleCount];
};

static uint32_t hash(uint32_t v) {
  v ^= v >> 16; v *= 0x7feb352d; v ^= v >> 15; v *= 0x846ca68b; v ^= v >> 16;
  return v;
}

static void doorsPose(Pose& p, uint32_t t, bool swinging) {
  float angle = 0;
  if (swinging) {
    // A heavy door: slow to start, then it swings wide.
    const float k = UiMotion::ease(t, openMs[Doors]) / float(UiMotion::full);
    angle = k * (0.35f + 0.65f * k) * 1.5707964f;
  }
  static constexpr float depth = 0.9f;  // How far the free edge recedes when fully open.
  const float turned = sinf(angle), c = cosf(angle), s = turned * depth;
  const float reach = HALF * c / (1 + s);  // Where the free edge is now, from the hinge.
  for (int i = 0; i < HALF; ++i) {
    const float d = i + 0.5f;  // Distance from the hinge.
    int16_t source = -1;
    uint16_t scale = 256;
    uint8_t shade = 0;
    bool edge = false;
    if (d < reach) {
      const float u = d / (HALF * c - d * s);  // 0 at the hinge, 1 at the free edge.
      source = int16_t(min(HALF - 1, int(u * HALF)));
      scale = uint16_t((1 + u * s) * 256);
      shade = uint8_t(min(255.0f, turned * (70 + 110 * u)));
      edge = angle > 0 && d + 1.5f >= reach;
    }
    p.source[i] = source;
    p.source[W - 1 - i] = source < 0 ? -1 : int16_t(W - 1 - source);
    p.scale[i] = p.scale[W - 1 - i] = scale;
    p.shade[i] = p.shade[W - 1 - i] = shade;
    p.edge[i] = p.edge[W - 1 - i] = edge;
  }
}

// t counts from shut() while filling and holding, from the start of the drain after that.
static void beerPose(Pose& p, uint32_t now, uint32_t t, bool draining) {
  static constexpr int below = H + 16, above = -34;  // Foam top: under the screen, over it.
  int level;
  p.streamLeft = p.streamRight = 0;
  if (!draining) {
    const int k = UiMotion::ease(t, closeMs[Beer]);
    level = below + (above - below) * k / UiMotion::full;
    // The stream from the tap thins out as the glass gets full.
    const int width = t < closeMs[Beer] ? 10 - 10 * k / UiMotion::full : 0;
    if (width > 1) {
      const int wobble = int(2 * sinf(now * 0.03f));
      p.streamLeft = int16_t(HALF - width / 2 + wobble);
      p.streamRight = int16_t(p.streamLeft + width);
    }
  } else {
    const int k = UiMotion::ease(t, openMs[Beer]);
    level = above + (H + 12 - above) * k / UiMotion::full;
  }
  p.gameAbove = draining;
  // The surface sloshes: two waves drifting against each other, calmer once full.
  const float slosh = draining ? 1.0f : 1.6f;
  for (int x = 0; x < W; ++x) {
    const float wave = slosh * (3 * sinf(x * 0.045f + now * 0.006f) + 2 * sinf(x * 0.11f - now * 0.009f));
    p.top[x] = int16_t(level + int(wave));
    p.foam[x] = uint8_t(11 + int(2.5f * sinf(x * 0.21f + now * 0.004f) + 1.5f * sinf(x * 0.53f)));
  }
  // Bubbles rise through the beer at their own speeds, wrapping round from the bottom.
  for (int i = 0; i < Pose::bubbleCount; ++i) {
    const uint32_t h = hash(i * 2654435761u + 17);
    const int speed = 50 + h % 90;                       // px per second
    const int travel = H + 24;
    const int y = H + 8 - int((uint64_t(now) * speed / 1000 + (h >> 8) % travel) % travel);
    p.bubbles[i] = {int16_t((h >> 16) % W), int16_t(y), int8_t(1 + (h >> 4) % 2)};
  }
}

// Lift Rush: the folding gate of an old lift (assets/lift/opening_gate_closed.webp), one half
// from each side. The halves are pulled out of the screen's sides and shut with a clank over the
// cover; once the game is up they fold back like a concertina (the bars bunch up and the
// lattice turns steep, as in opening_gate_folded.webp) and slip away off the sides.
// One half: its bars, counted from its own side of the screen. reach 0 = folded and gone,
// 1 = shut. The bars keep their width; the cells between them narrow, sampled sparser, which
// steepens the diagonals the way a real scissor gate's do.
static void liftHalf(Pose& p, const uint8_t* from, const uint8_t* to, bool right, float reach) {
  namespace A = LiftOpeningArt;
  static constexpr float folded = 0.12f;  // How much of every cell is left when folded.
  int stack = 0;
  for (int i = 0; i < A::barCount; ++i) stack += to[i] - from[i];
  for (int i = 0; i + 1 < A::barCount; ++i) stack += int((from[i + 1] - to[i]) * folded + 0.5f);
  // The first part of reach pulls the folded stack in from off the side; the rest unfolds it.
  static constexpr float pullIn = 0.18f;
  const float squeeze = folded + (1 - folded) * max(0.0f, (reach - pullIn) / (1 - pullIn));
  float d = -stack * (1 - min(1.0f, max(0.0f, reach / pullIn)));
  auto put = [&](int distance, int source) {
    if (distance < 0 || distance >= HALF) return;
    p.liftColumn[right ? W - 1 - distance : distance] = int16_t(right ? W - 1 - source : source);
  };
  for (int i = 0; i < A::barCount; ++i) {
    const int width = to[i] - from[i];
    for (int k = 0; k < width; ++k) put(int(floorf(d)) + k, from[i] + k);
    d = floorf(d) + width;
    if (i + 1 == A::barCount) break;
    const int cell = from[i + 1] - to[i];
    const int shown = max(1, int(cell * squeeze + 0.5f));
    for (int k = 0; k < shown; ++k) put(int(d) + k, to[i] + min(cell - 1, k * cell / shown));
    d += shown;
  }
}

static void liftPose(Pose& p, uint32_t t, bool opening) {
  namespace A = LiftOpeningArt;
  static constexpr uint32_t run = 480;     // closing: pulled shut, then a clank
  static constexpr uint32_t settle = 140;  // opening: a pause before it folds away
  float reach;
  if (!opening) {
    if (t < run) {
      const float u = t / float(run);
      reach = 1 - (1 - u) * (1 - u) * (1 - u);   // Pulled hard, slowing as it meets.
    } else {
      reach = 1 - 0.012f * sinf(3.14159265f * min(1.0f, (t - run) / float(closeMs[Lift] - run)));
    }
  } else {
    reach = t < settle ? 1 : 1 - UiMotion::ease(t - settle, openMs[Lift] - settle) / float(UiMotion::full);
  }
  for (int x = 0; x < W; ++x) p.liftColumn[x] = -1;
  liftHalf(p, A::leftBarFrom, A::leftBarTo, false, reach);
  liftHalf(p, A::rightBarFrom, A::rightBarTo, true, reach);
  p.gameBehind = opening;
}

// Night Visitors: an iron roller shutter, in the game's ink and paper, drops from the top
// over the cover, slams down and bounces twice. Once the game is up it jerks, sticks for a
// moment, then rolls up off the top. edge is the shutter's bottom edge on the screen.
static void shutterPose(Pose& p, uint32_t t, bool opening) {
  static constexpr uint32_t fall = 360;                    // closing: the drop, then bounces
  static constexpr uint32_t settle = 140, jerk = 200;      // opening: a pause, the stuck jerk, then up
  float edge;
  if (!opening) {
    if (t < fall) { const float u = t / float(fall); edge = H * u * u; }
    else {
      const float k = min(1.0f, (t - fall) / float(closeMs[Shutter] - fall));
      edge = H - 12 * (1 - k) * fabsf(sinf(2 * 3.14159265f * k));
    }
  } else if (t < settle) edge = H;
  else if (t < settle + jerk) edge = H - 9 * sinf(3.14159265f * (t - settle) / float(jerk));
  else {
    const float u = (t - settle - jerk) / float(openMs[Shutter] - settle - jerk);
    edge = H * (1 - min(1.0f, u * u * (3 - 2 * u)));
  }
  p.shutterEdge = int16_t(lroundf(edge));
  p.gameBehind = opening;
}

// Fills the pose for now; false when the opening has ended.
static bool pose(Pose& p) {
  uint8_t st = state.load();
  if (st == Idle) return false;
  const uint32_t now = millis();
  const uint8_t s = style.load();
  if (st == Shut) {
    const uint32_t shutFor = now - shutAt.load();
    const bool closed = shutFor >= closeMs[s];
    if (closed && ((drawn.load() == allBands && shutFor >= holdMs) || shutFor >= waitMs)) {
      swingAt = now;
      state = st = Swing;
    }
  } else if (now - swingAt.load() >= openMs[s]) {
    state = Idle;
    return false;
  }
  // The board's driver asks once per band: work it out once per frame.
  if (p.style == s && p.state == st && now - p.at < 12) return true;
  p.style = s;
  p.state = st;
  p.at = now;
  const uint32_t t = st == Shut ? now - shutAt.load() : now - swingAt.load();
  if (s == Shutter) shutterPose(p, t, st == Swing);
  else if (s == Lift) liftPose(p, t, st == Swing);
  else if (s == Beer) beerPose(p, now, t, st == Swing);
  else doorsPose(p, t, st == Swing);
  return true;
}

static void doorsRow(const Pose& p, int y, const uint16_t* frame, uint16_t* out) {
  const int fromMiddle = 2 * y + 1 - H;  // Twice the distance from the middle line.
  for (int x = 0; x < W; ++x) {
    const int source = p.source[x];
    if (source < 0) { out[x] = frame[x]; continue; }
    const int sy = (H * 256 + fromMiddle * p.scale[x]) / 512;
    if (sy < 0 || sy >= H) { out[x] = frame[x]; continue; }
    if (p.edge[x]) { out[x] = 0x18E3; continue; }
    const uint16_t pixel = cover[sy * W + source];
    out[x] = p.shade[x] ? UiMotion::blend(pixel, 0, p.shade[x]) : pixel;
  }
}

static void beerRow(const Pose& p, int y, const uint16_t* frame, uint16_t* out) {
  // The beer in Pour Time's mug (gmInitColors in main.cpp): white foam with light grey
  // specks, grey beer with a light grey surface line, darker grey toward the bottom.
  static constexpr uint16_t foamWhite = 0xF7BE, lightGrey = 0xCE79, grey = 0x8430, darkGrey = 0x5ACB;
  static constexpr uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const uint16_t* above = p.gameAbove ? frame : cover + y * W;
  for (int x = 0; x < W; ++x) {
    const int top = p.top[x];
    if (y < top) {
      // The stream from the tap, drawn like the game's: a light grey edge, white inside.
      if (x >= p.streamLeft && x < p.streamRight)
        out[x] = x == p.streamLeft || x + 1 == p.streamRight ? lightGrey : foamWhite;
      else
        out[x] = above[x];
      continue;
    }
    const int f = y - top;
    if (f < p.foam[x]) {
      // Foam: a light grey rim on top and underneath, a few specks in between.
      const bool speck = hash(x * 131 + f * 7919) % 13 == 0;
      out[x] = f == 0 || f + 1 == p.foam[x] || speck ? lightGrey : foamWhite;
      continue;
    }
    const int below = f - p.foam[x];
    if (below == 0) { out[x] = lightGrey; continue; }  // The surface line.
    // Even grey beer like in the mug, turning darker grey only at the bottom of the screen.
    const int depth = y < H - 24 ? 0 : (y - (H - 24)) * 16 / 24;
    out[x] = bayer[y & 3][x & 3] < 16 - depth ? grey : darkGrey;
  }
  for (const auto& b : p.bubbles) {
    const int dy = y - b.y;
    if (dy < -b.r || dy > b.r) continue;
    for (int dx = -b.r; dx <= b.r; ++dx) {
      const int x = b.x + dx;
      if (x < 0 || x >= W || dx * dx + dy * dy > b.r * b.r + 1) continue;
      if (y < p.top[x] + p.foam[x] + 2) continue;  // Only inside the beer.
      out[x] = dx < 0 && dy < 0 ? foamWhite : lightGrey;
    }
  }
}

static void liftRow(const Pose& p, int y, const uint16_t* frame, uint16_t* out) {
  namespace A = LiftOpeningArt;
  const uint16_t* behind = p.gameBehind ? frame : cover + y * W;
  const uint8_t* gate = A::gate[y];
  for (int x = 0; x < W; ++x) {
    const int column = p.liftColumn[x];
    out[x] = column >= 0 ? A::palette[gate[column]] : behind[x];
  }
}

// Row y as the panel shows it: the opening over the game's frame row.
static void shutterRow(const Pose& p, int y, const uint16_t* frame, uint16_t* out) {
  static constexpr uint16_t paper = rgb(230, 230, 205), ink = rgb(16, 16, 16);  // The game's own two colours.
  const int edge = p.shutterEdge;
  const uint16_t* behind = p.gameBehind ? frame : cover + y * W;
  if (y < edge) {
    // The shutter (assets/night_opening_shutter.webp), its bottom bar at the edge.
    const uint8_t* bits = NightOpeningArt::shutter[y - edge + H];
    for (int x = 0; x < W; ++x) out[x] = bits[x >> 3] & (0x80 >> (x & 7)) ? paper : ink;
    return;
  }
  // A dithered shadow just under the bottom bar.
  const int below = y - edge;
  for (int x = 0; x < W; ++x)
    out[x] = edge > 0 && below < 4 && ((x + y) & (below < 2 ? 1 : 3)) == 0 ? ink : behind[x];
}

static void row(const Pose& p, int y, const uint16_t* frame, uint16_t* out) {
  if (p.style == Shutter) shutterRow(p, y, frame, out);
  else if (p.style == Lift) liftRow(p, y, frame, out);
  else if (p.style == Beer) beerRow(p, y, frame, out);
  else doorsRow(p, y, frame, out);
}
}
