// Resource pack written by scripts/robots/build_pack.py.
#pragma once
#include "rb_core.h"

namespace rb {

struct Image {
  uint16_t w = 0, h = 0;
  const uint8_t* px = nullptr;     // palette indices, 0 = transparent
  const uint8_t* emit = nullptr;   // optional bit mask (LSB first): pixel ignores darkness
  bool emitAt(int i) const { return emit && (emit[i >> 3] >> (i & 7)) & 1; }
};

enum Anchor { GRIP_L, GRIP_R, NAPE, EYE, EYE_DIM, FEET, ANCHORS };

struct Frame {
  char name[16];
  int16_t x, y, w, h;   // rect in the atlas
  int16_t ox, oy;       // top-left relative to the feet point (facing right)
  int16_t a[ANCHORS][2];// anchors relative to the rect
};

struct Sound { const int16_t* s = nullptr; uint32_t n = 0; };

class Pack {
public:
  bool load(Platform& p, const char* path);
  const Image* image(const char* name) const;
  const Sound* sound(const char* name) const;
  const Frame* frame(const char* name) const;
  uint8_t nearest(int r, int g, int b) const;   // closest palette index (never 0)

  int nColors = 0;
  uint8_t rgb[256][3] = {};
  const Frame* frames = nullptr;
  int frameCount = 0;

private:
  struct Entry { char name[40]; uint32_t type, off, len; };
  uint8_t* data = nullptr;
  size_t size = 0;
  const Entry* entries = nullptr;
  int count = 0;
  static constexpr int MAXIMG = 64, MAXSND = 32;
  Image images[MAXIMG]; const char* imageNames[MAXIMG] = {}; int nImages = 0;
  Sound sounds[MAXSND]; const char* soundNames[MAXSND] = {}; int nSounds = 0;
};

}  // namespace rb
