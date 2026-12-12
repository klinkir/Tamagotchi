#include "standby_core.h"
#include "Print.h"
#include <Adafruit_GFX.h>
#include "standby_screen.h"
#include <cassert>
#include <set>

using namespace Controls;

static_assert(sizeof(StandbyArt::palette) / sizeof(StandbyArt::palette[0]) <= 32);

constexpr bool canOpenGames(Key first, Key second) {
  Standby::Wake wake;
  if (wake.update(Down, 1) || wake.eyes != 0) return false;
  if (wake.update(first, 0) || wake.eyes != first) return false;
  if (wake.update(first | Right, 0) || wake.eyes != first) return false;
  if (wake.update(second | Down, 1) || !wake.awake()) return false;
  if (wake.update(Up | Right, -1)) return false;
  return wake.update(Down, 0) && wake.update(0, 1);
}

static_assert(canOpenGames(A, B));
static_assert(canOpenGames(B, A));
static_assert([] {
  Standby::Wake wake;
  return !wake.update(A | B, 0) && wake.awake() && wake.update(0, 1);
}());

constexpr bool songAfter(const uint16_t* keys, int n) {
  Standby::SongCode code;
  bool fired = false;
  for (int i = 0; i < n; ++i) fired = code.update(keys[i], 0);
  return fired;
}
constexpr uint16_t songKeys[] = {A, A, A, B, B, B};
constexpr uint16_t moreAs[] = {B, A, A, A, A, B, B, B};
constexpr uint16_t twoAs[] = {A, A, B, B, B};
constexpr uint16_t broken[] = {A, A, A, B, Down, B, B};
constexpr uint16_t restarted[] = {A, A, A, B, A, A, A, B, B, B};
static_assert(songAfter(songKeys, 6) && songAfter(moreAs, 8) && songAfter(restarted, 10));
static_assert(!songAfter(songKeys, 5) && !songAfter(twoAs, 5) && !songAfter(broken, 7));

int main(int argc, char** argv) {
  Standby::EyeMotion motion;
  assert(motion.update(A, 100) && motion.from == 0 && motion.to == A);
  assert(!motion.update(A | B, 125) && motion.to == A);
  assert(motion.update(A | B, 100 + Standby::EyeMotion::duration));
  assert(motion.from == A && motion.to == (A | B));
  assert(motion.update(A | B, 100 + 2 * Standby::EyeMotion::duration));
  assert(!motion.active && motion.from == (A | B));

  std::set<int> percentages;
  for (int i = 0; i < 32; ++i) {
    const auto sample = Standby::DisplayData::randomExample();
    assert(sample.hour < 24 && sample.minute < 60);
    assert(sample.day >= 1 && sample.day <= 28 && sample.month >= 1 && sample.month <= 12);
    assert(sample.year >= 2024 && sample.year <= 2026);
    assert(sample.daysTogether >= 1 && sample.daysTogether <= 999);
    assert(sample.battery >= 20 && sample.battery <= 100);
    percentages.insert(sample.battery);
  }
  assert(percentages.size() > 1);
  const Standby::DisplayData example{1, 9, 27, 4, 2025, 577, 87};

  GFXcanvas16 screen(320, 240);
  int leftEye[4] = {}, rightEye[4] = {}, leftRays[4] = {}, rightRays[4] = {};
  const auto brightPixels = [&screen](int x0, int y0, int x1, int y1) {
    int lit = 0;
    for (int y = y0; y < y1; ++y) {
      for (int x = x0; x < x1; ++x) lit += screen.getPixel(x, y) >= 0x94B2;
    }
    return lit;
  };
  const uint16_t frames[] = {0, A, B, A | B};
  for (int i = 0; i < 4; ++i) {
    Standby::Wake wake;
    wake.update(frames[i], 0);
    Standby::drawScreen(screen, wake, example);
    assert(!brightPixels(0, 0, 320, 21));
    assert(!brightPixels(0, 220, 320, 240));
    assert(!brightPixels(0, 0, 12, 240));
    assert(!brightPixels(309, 0, 320, 240));
    leftEye[i] = brightPixels(171, 138, 187, 153);
    rightEye[i] = brightPixels(240, 138, 256, 153);
    leftRays[i] = brightPixels(108, 116, 132, 140);
    rightRays[i] = brightPixels(285, 116, 310, 150);
    assert(!brightPixels(20,184,115,212));
    assert(brightPixels(204,112,216,121)==108);

    if (argc > 1) {
      std::ofstream out(std::string(argv[1]) + "-" + std::to_string(i) + ".ppm", std::ios::binary);
      out << "P6\n320 240\n255\n";
      for (int pixel = 0; pixel < 320 * 240; ++pixel) {
        const uint16_t c = screen.getBuffer()[pixel];
        const char rgb[] = {char((c >> 11) * 255 / 31), char(((c >> 5) & 63) * 255 / 63), char((c & 31) * 255 / 31)};
        out.write(rgb, sizeof(rgb));
      }
      assert(out.good());
    }
  }
  assert(leftEye[0] > leftEye[1] && leftEye[2] > leftEye[1] && leftEye[0] > leftEye[3]);
  assert(rightEye[0] > rightEye[2] && rightEye[1] > rightEye[2] && rightEye[0] > rightEye[3]);
  assert(leftRays[1] > leftRays[0] && leftRays[3] > leftRays[0]);
  assert(rightRays[2] > rightRays[0]);
  Standby::Wake sleeping;
  Standby::drawScreen(screen, sleeping, example);
  const uint16_t nose = screen.getPixel(209, 175);
  const uint16_t forehead = screen.getPixel(204, 104);
  Standby::drawEyeMotion(screen, 0, A, 115);
  const int partlyOpen = brightPixels(171, 138, 187, 153);
  assert(partlyOpen < leftEye[0] && partlyOpen > leftEye[1]);
  assert(screen.getPixel(209, 175) == nose && screen.getPixel(204, 104) == forehead);

  Standby::drawEyeMotion(screen, 0, A, 154);
  const int emerging = brightPixels(105, 121, 138, 168);
  Standby::drawEyeMotion(screen, 0, A, 256);
  assert(emerging > 0 && emerging < brightPixels(105, 121, 138, 168));
  Standby::drawEyeMotion(screen, A, A | B, 176);
  assert(brightPixels(280, 114, 308, 150) > 0);
  Standby::drawEyeMotion(screen, A, A | B, 256);
  assert(!brightPixels(280, 114, 308, 150));

  const auto rayCenter = [&screen](int x0, int x1) {
    int total = 0, count = 0;
    for (int y = 114; y < 168; ++y) {
      for (int x = x0; x < x1; ++x) {
        if (screen.getPixel(x, y) >= 0x94B2) { total += x; ++count; }
      }
    }
    assert(count > 0);
    return total / count;
  };
  Standby::drawScreen(screen, sleeping, example);
  Standby::drawEyeMotion(screen, 0, A, 115);
  const int leftStart = rayCenter(104, 136);
  Standby::drawEyeMotion(screen, 0, A, 256);
  assert(leftStart >= rayCenter(104, 136) + 6);
  Standby::drawScreen(screen, sleeping, example);
  Standby::drawEyeMotion(screen, 0, B, 115);
  const int rightStart = rayCenter(280, 309);
  Standby::drawEyeMotion(screen, 0, B, 256);
  assert(rightStart <= rayCenter(280, 309) - 6);

  // Incremental drawing must preserve the native lettering and settle identically
  // for either button order, including skipped intermediate frames.
  GFXcanvas16 expected(320,240);
  Standby::Wake unlocked;
  unlocked.eyes = A | B;
  Standby::drawScreen(expected, unlocked, example);
  for (auto first : {A,B}) {
    Standby::drawScreen(screen,sleeping,example);
    for (int stage=0; stage<2; ++stage) {
      for (int p : {0,41,94,151,219,256}) {
        Standby::drawEyeMotion(screen,stage ? first : 0,stage ? A|B : first,p);
        for(int y=0;y<240;++y) for(int x=0;x<320;++x) {
          auto pixel=screen.getPixel(x,y);
          if(x<100 && y<160) assert(pixel==expected.getPixel(x,y));
          assert(pixel==Standby::background || pixel==Standby::outline);
        }
      }
    }
    for(int y=0;y<240;++y) for(int x=0;x<320;++x)
      assert(screen.getPixel(x,y)==expected.getPixel(x,y));
  }
}
