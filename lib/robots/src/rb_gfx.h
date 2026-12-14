// Frame composition: everything is drawn as palette indices into an 8-bit buffer, then one
// pass turns it into RGB565 through a light map (80x60 cells, bilinear, ordered dither).
// Pixels flagged emissive (lamp, eyes, sparks) keep full brightness in the dark.
#pragma once
#include "rb_pack.h"

namespace rb {

class Gfx {
public:
  static constexpr int W = SCREEN_W, H = SCREEN_H, LW = W / 4 + 1, LH = H / 4 + 1;
  static constexpr int FULL = 256;   // light value of "colours as drawn"

  void init(const Pack* p);
  void clear(uint8_t c = 0);

  // Drawing in screen pixels. shade: 0..2 steps darker. clip*: screen rows outside are skipped.
  void blit(const Image* im, int x, int y, bool flip = false, int shade = 0,
            int clipTop = -100000, int clipBottom = 100000);
  void blitRegion(const Image* im, int sx, int sy, int w, int h, int dx, int dy, bool flip = false, int shade = 0);
  // Hero frame placed by its feet point. Anchors follow the same mirror rule (anchorAt).
  void blitFrame(const Image* atlas, const Frame* f, int feetX, int feetY, bool flip, bool glow = true,
                 int bob=0,int lean=0,int nod=0,const Frame* legs=nullptr,bool upperOnly=false);
  // Image rotated by `ang` radians around its own point (px,py), which lands on screen (cx,cy).
  void blitRotated(const Image* im, float cx, float cy, float px, float py, float ang);
  void pixel(int x, int y, uint8_t c, bool emit = false);
  void rect(int x, int y, int w, int h, uint8_t c, bool emit = false);
  void line(float x0, float y0, float x1, float y1, uint8_t c, bool emit = false);

  // Light. Levels: 1.0 = colours as drawn, 0 = black, up to 2.0 = washed towards white.
  void ambient(float level);
  void addLight(float cx, float cy, float radius, float amount);
  void lightRect(int x0, int y0, int x1, int y1, float amount);
  float fade = 1.0f;                  // whole picture incl. emissive pixels (transitions)

  void tintSpan(int x0,int x1,int y,int tint);
  void resolve(uint16_t* fb) const;   // RGB565, row-major 320x240

  uint8_t darker(uint8_t i, int steps) const { return steps <= 0 ? i : dark[steps > 2 ? 2 : steps][i]; }
  uint8_t col(int r, int g, int b) const { return pack->nearest(r, g, b); }
  const Pack* pack = nullptr;

private:
  uint8_t lens[3][256];
  uint8_t idx[W * H];
  uint8_t em[W * H / 8];
  int16_t lm[LH][LW];
  uint16_t lut[33][256];
  uint8_t dark[3][256];
  void put(int x, int y, uint8_t c, bool e) {
    int i = y * W + x;
    idx[i] = c;
    if (e) em[i >> 3] |= 1 << (i & 7); else em[i >> 3] &= ~(1 << (i & 7));
  }
};

// World position of a frame anchor when the feet stand on (fx,fy).
inline Vec2 anchorAt(const Frame* f, int which, float fx, float fy, bool flip) {
  Vec2 v;
  v.y = fy + f->oy + f->a[which][1];
  v.x = flip ? fx - f->ox - f->a[which][0] : fx + f->ox + f->a[which][0];
  return v;
}

}  // namespace rb
