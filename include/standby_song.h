#pragma once
// Lock-screen easter egg (A A A, then B B B): the pet shrinks and steps a little to the
// right, the clock and the rest dissolve, and the song types itself out on the left in
// the pixel subtitle font.
#include <Arduino.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include "game_memory.h"
#include "night_subtitle_font.h"
#include "standby_screen.h"
#include "ui_motion.h"

namespace StandbySong {
static const char* const lyrics[] = {
  "Тупица и голубой,",
  "тупица и голубой",
  "Взрослые думают,",
  "что я тупица и голубой",
  "",
  "Пиздец, я воскрес,",
  "меня дёргает везде",
  "Ну а что потом?",
  "Буду твоим пёсиком",
  "(Погоди, что?)",
  "Буду твоим пёсиком",
  "(Погоди, что?)",
  "Буду твоим пёсиком",
  "♪",  // the words are over; the music plays on
};
constexpr int lyricCount = sizeof(lyrics) / sizeof(lyrics[0]);
// When each line is sung, ms into the clip (include/standby_song_audio.h): from the
// user's breakdown of the cut, pairs split by syllables. The note comes with the closing
// music.
static constexpr uint16_t lineMs[] = {
  300, 1550, 2800, 4120, 6100, 6100, 7350, 9100, 10140, 11600, 12760, 14800, 15780, 17500,
};
static_assert(sizeof(lineMs) / sizeof(lineMs[0]) == lyricCount, "one time per lyric line");
constexpr uint32_t songMs = 21000;  // clip length; its last 2.5 s fade out

// Text column on the left; the pet takes whatever is left on the right (see Placement).
constexpr int textX = 16, textRight = 175, textTop = 20, textBottom = 224, lineH = 15;
constexpr int visibleRows = (textBottom - textTop) / lineH;
constexpr int petGap = 10, petMargin = 6;  // pet to text, pet to screen edge
constexpr uint32_t moveMs = 750, charMs = 55, scrollMs = 180;
// The clip starts this long after the egg so the first word lands as the pet arrives.
constexpr uint32_t audioDelayMs = moveMs - lineMs[0];
static_assert(lineMs[0] <= moveMs, "first word after the pet has moved");

// The next code point of a UTF-8 string.
static uint16_t next(const char*& s) {
  const uint8_t a = uint8_t(*s++);
  if (a < 0x80) return a;
  if ((a & 0xe0) == 0xc0) return uint16_t(((a & 0x1f) << 6) | (uint8_t(*s++) & 0x3f));
  const uint8_t b = uint8_t(*s++) & 0x3f, c = uint8_t(*s++) & 0x3f;
  return uint16_t(((a & 0x0f) << 12) | (b << 6) | c);
}
static const NightSubtitleFont::Glyph* glyph(uint16_t code) {
  for (const auto& g : NightSubtitleFont::glyphs) if (g.code == code) return &g;
  return nullptr;
}
// "♪" is not in the font: it is drawn as noteIcon below.
constexpr uint16_t noteCode = 0x266A;
static constexpr struct { int w, h; const char* rows; } noteIcon{7, 10,
  "...##.." "...###." "...#.##" "...#..#" "...#..." "...#..." ".###..." "####..." "####..." ".##...."};
static int advance(uint16_t code) {
  if (code == noteCode) return noteIcon.w + 1;
  const auto* g = glyph(code);
  return g ? g->width + 1 : 4;
}
static int width(const char* s, const char* end) {
  int w = 0;
  while (s < end) w += advance(next(s));
  return w;
}

// One wrapped row of the column: [begin,end) of a lyric, when it starts typing (ms into
// the clip) and how long each letter takes.
struct Row { const char* begin; const char* end; int chars; uint32_t at; int line; uint32_t step; };
constexpr int maxRows = 40;

struct Layout {
  Row rows[maxRows];
  int count = 0;
  uint32_t typedMs = 0;  // when the last character lands
  int widest = 0;        // widest row, px
  int lyric = 0;         // lyric line the rows being added come from

  Layout() {
    for (lyric = 0; lyric < lyricCount; ++lyric) {
      const char* s = lyrics[lyric];
      uint32_t t = lineMs[lyric];
      if (!*s) { add(s, s, t, charMs); continue; }
      // Type the line within 80% of the time until the next one, at most charMs a letter.
      int letters = 0;
      for (const char* p = s; *p; ++letters) next(p);
      const uint32_t window = (lyric + 1 < lyricCount ? lineMs[lyric + 1] : songMs) - t;
      uint32_t step = window * 4 / 5 / uint32_t(letters > 0 ? letters : 1);
      if (step > charMs) step = charMs;
      if (step < 15) step = 15;
      while (*s) {
        // Greedy word wrap; a word wider than the column is cut by letters.
        const char* end = s;
        const char* fit = s;
        while (*end) {
          const char* word = end;
          while (*word == ' ') ++word;
          const char* wordEnd = word;
          while (*wordEnd && *wordEnd != ' ') ++wordEnd;
          if (width(s, wordEnd) > textRight - textX) break;
          fit = end = wordEnd;
        }
        if (fit == s) {  // nothing fits whole: take as many letters as fit
          const char* p = s;
          while (*p) { const char* q = p; next(q); if (width(s, q) > textRight - textX) break; p = q; }
          fit = p > s ? p : s + 1;
        }
        const int chars = add(s, fit, t, step);
        t += chars * step;
        s = fit;
        while (*s == ' ') ++s;
      }
      typedMs = max(typedMs, t);
    }
  }

  int add(const char* b, const char* e, uint32_t at, uint32_t step) {
    widest = max(widest, width(b, e));
    int chars = 0;
    for (const char* p = b; p < e; ++chars) next(p);
    if (count < maxRows) rows[count++] = {b, e, chars, at, lyric, step};
    return chars;
  }

  // Lyric line being sung at t (that of the newest row started), -1 before the first.
  int lineAt(uint32_t t) const {
    int line = -1;
    for (int i = 0; i < count && rows[i].at <= t; ++i) line = rows[i].line;
    return line;
  }
  // Pixels the column has scrolled up at time t (rows keep the newest one on screen).
  int scroll(uint32_t t) const {
    int px = 0;
    for (int i = visibleRows; i < count && rows[i].at <= t; ++i)
      px += lineH * UiMotion::ease(t - rows[i].at, scrollMs) / UiMotion::full;
    return px;
  }
};

static constexpr uint8_t bayer4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

// fade 0..16 drops pixels in 4x4 ordered-dither order (16 = gone).
template <typename Display>
static void glyphAt(Display& d, int x, int y, const NightSubtitleFont::Glyph& g, int fade) {
  for (int row = 0; row < NightSubtitleFont::height; ++row) {
    const int py = y + row;
    if (py < textTop || py >= textBottom) continue;
    const uint16_t bits = pgm_read_word(&NightSubtitleFont::rows[g.at + row]);
    for (int col = 0; col < g.width; ++col)
      if ((bits & (1u << col)) && bayer4[py & 3][(x + col) & 3] >= fade)
        d.drawPixel(x + col, py, Standby::outline);
  }
}

// The column as typed by time t (ms into the clip); fade dissolves it (see glyphAt).
template <typename Display>
static void drawText(Display& d, const Layout& layout, uint32_t t, int fade = 0) {
  const int top = textTop + 1 - layout.scroll(t);
  for (int i = 0; i < layout.count; ++i) {
    const Row& r = layout.rows[i];
    if (r.at > t) break;
    const int y = top + i * lineH;
    if (y + lineH <= textTop || y >= textBottom) continue;
    int shown = int((t - r.at) / r.step) + 1;
    const char* s = r.begin;
    int x = textX;
    while (s < r.end && shown-- > 0) {
      const uint16_t code = next(s);
      if (code == noteCode) {
        for (int ry = 0; ry < noteIcon.h; ++ry)
          for (int rx = 0; rx < noteIcon.w; ++rx) {
            const int px = x + rx, py = y + 1 + ry;
            if (noteIcon.rows[ry * noteIcon.w + rx] == '#' && py >= textTop && py < textBottom &&
                bayer4[py & 3][px & 3] >= fade)
              d.drawPixel(px, py, Standby::outline);
          }
        x += noteIcon.w + 1;
        continue;
      }
      const auto* g = glyph(code);
      if (g) { glyphAt(d, x, y, *g, fade); x += g->width + 1; } else x += 4;
    }
    // Blinking underscore cursor on the row being typed.
    const bool current = i + 1 == layout.count || layout.rows[i + 1].at > t;
    if (current && !fade && ((t / 260) & 1) == 0 && y + 12 < textBottom)
      d.fillRect(x + 1, y + 10, 4, 2, Standby::outline);
  }
}

// Big scratch buffers go to PSRAM on the P4, where internal RAM is short.
static void* bigAlloc(size_t bytes) {
#if defined(CONFIG_IDF_TARGET_ESP32P4) && defined(ARDUINO_ARCH_ESP32)
  if (void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) return p;
#endif
  return malloc(bytes);
}

// Leaves only the pet itself in a full-size pet frame and moves the rest to `extras`:
// the rays by its eye (specks wholly beside its body) and the ground under it (tiny
// specks along the bottom of its body). Returns false without memory.
static bool isolatePet(uint16_t* pet, GFXcanvas1& extras) {
  constexpr int W = 320, H = 240, N = W * H, maxParts = 1024;
  struct Part { int size, left, right, top, bottom; };
  uint16_t* label = (uint16_t*)bigAlloc(N * sizeof(uint16_t));
  int32_t* queue = (int32_t*)bigAlloc(N * sizeof(int32_t));
  Part* parts = (Part*)bigAlloc(maxParts * sizeof(Part));
  if (!label || !queue || !parts) { free(label); free(queue); free(parts); return false; }
  memset(label, 0, N * sizeof(uint16_t));
  // 8-connected white parts; id 0 = black.
  int count = 0, body = 0;
  for (int start = 0; start < N && count < maxParts - 1; ++start) {
    if (label[start] || pet[start] == Standby::background) continue;
    const uint16_t id = uint16_t(++count);
    Part part{0, W, -1, H, -1};
    int head = 0, tail = 0;
    label[start] = id; queue[tail++] = start;
    while (head < tail) {
      const int i = queue[head++], x = i % W, y = i / W;
      ++part.size;
      part.left = min(part.left, x); part.right = max(part.right, x);
      part.top = min(part.top, y); part.bottom = max(part.bottom, y);
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
          const int nx = x + dx, ny = y + dy;
          if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
          const int j = ny * W + nx;
          if (!label[j] && pet[j] != Standby::background) { label[j] = id; queue[tail++] = j; }
        }
    }
    parts[id] = part;
    if (!body || part.size > parts[body].size) body = id;
  }
  if (body) {
    const Part& b = parts[body];
    for (int i = 0; i < N; ++i) {
      if (!label[i] || label[i] == body) continue;
      const Part& p = parts[label[i]];
      const bool beside = p.right < b.left || p.left > b.right;
      const bool ground = p.size <= 12 && p.top >= b.bottom - 8;
      if (!beside && !ground) continue;
      extras.drawPixel(i % W, i / W, 1);
      pet[i] = Standby::background;
    }
  }
  free(label); free(queue); free(parts);
  return true;
}

// Where the pet is at rest during the song: its bounding box in the full-size frame
// (left..right, top..bottom, exclusive ends), and the biggest scale (/256) that fits it
// between the text column and the right edge, centred there.
struct Placement {
  int left = 0, top = 0, right = 320, bottom = 240;
  int restX = 0, restY = 0, restScale = 256;
  int petX() const { return (left + right) / 2; }
  int petY() const { return (top + bottom) / 2; }

  Placement(const uint16_t* pet, const Layout& layout) {
    left = 320; top = 240; right = bottom = 0;
    for (int y = 0; y < 240; ++y)
      for (int x = 0; x < 320; ++x)
        if (pet[y * 320 + x] != Standby::background) {
          left = min(left, x); right = max(right, x + 1);
          top = min(top, y); bottom = max(bottom, y + 1);
        }
    if (right <= left) { left = 0; top = 0; right = 320; bottom = 240; }
    const int areaLeft = textX + layout.widest + petGap, areaRight = 320 - petMargin;
    const int areaTop = petMargin, areaBottom = 240 - petMargin;
    restScale = min(256, min((areaRight - areaLeft) * 256 / (right - left),
                             (areaBottom - areaTop) * 256 / (bottom - top)));
    restX = (areaLeft + areaRight) / 2;
    restY = (areaTop + areaBottom) / 2;
  }
};

// The pet frame scaled by `scale`/256 about the centre of its box and moved so that
// centre lands at (cx,cy). Nearest pixel, so it stays pixel art.
template <typename Display>
static void drawPet(Display& d, const uint16_t* pet, const Placement& p, int scale, int cx, int cy) {
  const int petX = p.petX(), petY = p.petY();
  const int x0 = cx + (p.left - petX) * scale / 256 - 1, x1 = cx + (p.right - petX) * scale / 256 + 1;
  const int y0 = cy + (p.top - petY) * scale / 256 - 1, y1 = cy + (p.bottom - petY) * scale / 256 + 1;
  for (int y = max(0, y0); y < min(240, y1); ++y) {
    const int sy = petY + (y - cy) * 256 / scale;
    if (sy < 0 || sy >= 240) continue;
    for (int x = max(0, x0); x < min(320, x1); ++x) {
      const int sx = petX + (x - cx) * 256 / scale;
      if (sx < 0 || sx >= 320) continue;
      const uint16_t c = pet[sy * 320 + sx];
      if (c != Standby::background) d.drawPixel(x, y, c);
    }
  }
}

// The date, clock, battery and the pet's extras (drawn once into `info`) through a 4x4
// ordered dither:
// all of it at fade 0, none at UiMotion::full, so it dissolves pixel by pixel.
template <typename Display>
static void drawInfo(Display& d, GFXcanvas1& info, int fade) {
  static constexpr uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const int level = fade * 16 / UiMotion::full;
  if (level >= 16) return;
  for (int y = 0; y < 240; ++y)
    for (int x = 0; x < 320; ++x)
      if (bayer[y & 3][x & 3] >= level && info.getPixel(x, y)) d.drawPixel(x, y, Standby::outline);
}

// ---------------------------------------------------------------- song effects
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// The pet's box on screen at rest (scaled), for placing things around it.
struct PetBox { int left, top, right, bottom; };
static PetBox restBox(const Placement& p) {
  const int halfW = (p.right - p.left) * p.restScale / 512, halfH = (p.bottom - p.top) * p.restScale / 512;
  return {p.restX - halfW, p.restY - halfH, p.restX + halfW, p.restY + halfH};
}

// Twinkling stars all over the screen while the song plays: spots on a jittered grid,
// never on the pet. Among the text they stay small and dim and keep clear of every
// line's letters (at both ends of the scroll), so the words read as before. Each star
// fades in during the first second, then twinkles on its own rhythm.
static constexpr uint16_t starColors[] = {rgb(255, 255, 255), rgb(255, 240, 170), rgb(190, 220, 255)};
static constexpr uint16_t dimStarColors[] = {rgb(130, 130, 140), rgb(140, 132, 96), rgb(104, 120, 150)};
template <typename Display>
static void drawStars(Display& d, const Layout& layout, const Placement& p, uint32_t t) {
  const PetBox box = restBox(p);
  const int lastScroll = layout.count > visibleRows ? (layout.count - visibleRows) * lineH : 0;
  const int textEdge = textX + layout.widest + 12;  // right edge of the text column
  // Whether a star reaching `reach` px from (x,y) stays clear of all letters.
  auto clearOfText = [&](int x, int y, int reach) {
    for (int i = 0; i < layout.count; ++i) {
      const Row& r = layout.rows[i];
      if (r.end == r.begin) continue;
      const int w = width(r.begin, r.end);
      for (int scroll : {0, lastScroll}) {
        const int top = textTop + 1 + i * lineH - scroll;  // ink: rows 1..12 of the glyph box
        if (x + reach + 2 >= textX && x - reach - 2 < textX + w &&
            y + reach + 2 >= top + 1 && y - reach - 2 < top + 13)
          return false;
      }
    }
    return true;
  };
  constexpr int cell = 20;
  for (int gy = 0; gy < 240 / cell; ++gy)
    for (int gx = 0; gx < 320 / cell + 1; ++gx) {
      const uint32_t h = uint32_t(gx * 73856093u) ^ uint32_t(gy * 19349663u);
      const int x = gx * cell + int(h % 17), y = gy * cell + int((h >> 8) % 17);
      if (x < 4 || y < 6 || x > 315 || y > 234) continue;
      if (x > box.left - 10 && x < box.right + 10 && y > box.top - 10 && y < box.bottom + 10) continue;
      const bool amongText = x < textEdge;
      // 1..3 in the open (some stars bigger than others), only 1 among the text.
      const int peak = amongText ? 1 : 1 + int((h >> 20) % 3);
      if (amongText && !clearOfText(x, y, peak * 2 + 1)) continue;
      const uint32_t born = (h >> 4) % 900;
      if (t < born) continue;
      const uint32_t period = 1100 + (h >> 12) % 900, cycle = (t + (h >> 16) % period) % period;
      const int half = int(period) / 2;
      const int c = int(cycle);
      int size = c < half ? c * (peak + 1) / half : (int(period) - c) * (peak + 1) / half;
      if (t - born < 300) size = size * int(t - born) / 300;
      const uint16_t color = (amongText ? dimStarColors : starColors)[(h >> 24) % 3];
      if (size <= 0) { d.drawPixel(x, y, color); continue; }
      d.fillRect(x - 1, y - 1, 2, 2, color);
      d.fillRect(x - 1 - size * 2, y - 1, size * 4 + 2, 2, color);
      d.fillRect(x - 1, y - 1 - size * 2, 2, size * 4 + 2, color);
      if (size >= 3) {
        d.drawPixel(x - 3, y - 3, color); d.drawPixel(x + 2, y - 3, color);
        d.drawPixel(x - 3, y + 2, color); d.drawPixel(x + 2, y + 2, color);
      }
    }
}

// Whole lock screen for one moment of the egg. aside: 0 = pet in its usual place with
// the clock around it, UiMotion::full = clock gone, pet at its Placement on the right.
// layout: the song text, or null before it starts; textT: ms into the clip.
// singing: the pet dances and stars twinkle; once it is false (walking back) the text
// dissolves along with `aside`.
template <typename Display>
static void drawFrame(Display& d, const uint16_t* pet, const Placement& p, GFXcanvas1& info,
                      int aside, const Layout* layout, uint32_t textT, bool singing) {
  d.fillScreen(Standby::background);
  drawInfo(d, info, aside);
  const int bob = singing && (textT / 380) % 2 ? 2 : 0;  // dancing to the beat
  const int scale = 256 + (p.restScale - 256) * aside / UiMotion::full;
  drawPet(d, pet, p, scale, p.petX() + (p.restX - p.petX()) * aside / UiMotion::full,
          p.petY() + (p.restY - p.petY()) * aside / UiMotion::full - bob);
  if (!layout) return;
  if (singing) drawStars(d, *layout, p, textT);
  drawText(d, *layout, textT, singing ? 0 : 16 * (UiMotion::full - aside) / UiMotion::full);
}
}  // namespace StandbySong
