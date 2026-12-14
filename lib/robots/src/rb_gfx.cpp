#include "rb_gfx.h"

namespace rb {

static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

void Gfx::init(const Pack* p) {
  pack = p;
  for (int l = 0; l <= 32; l++) {
    float f = l / 16.0f;
    for (int i = 0; i < 256; i++) {
      float c[3];
      for (int k = 0; k < 3; k++) {
        float v = i < p->nColors ? p->rgb[i][k] : 0;
        c[k] = f <= 1 ? v * f : v + (255 - v) * (f - 1) * 0.55f;
      }
      int r = (int)c[0], g = (int)c[1], b = (int)c[2];
      lut[l][i] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    }
  }
  for (int i = 0; i < 256; i++) {
    dark[0][i] = (uint8_t)i;
    if (i == 0 || i >= p->nColors) { dark[1][i] = dark[2][i] = (uint8_t)i; continue; }
    dark[1][i] = p->nearest(p->rgb[i][0] * 72 / 100, p->rgb[i][1] * 72 / 100, p->rgb[i][2] * 72 / 100);
    dark[2][i] = p->nearest(p->rgb[i][0] * 50 / 100, p->rgb[i][1] * 50 / 100, p->rgb[i][2] * 50 / 100);
  }
  // Precompute three coloured glass filters once for the patrol lamps.
  const int tint[3][3]={{116,189,207},{253,170,54},{255,66,34}};
  for(int mode=0;mode<3;++mode) for(int i=0;i<256;++i) {
    auto c=p->rgb[i];
    lens[mode][i]=p->nearest((c[0]*3+tint[mode][0])/4,
                             (c[1]*3+tint[mode][1])/4,(c[2]*3+tint[mode][2])/4);
  }
  clear();
  ambient(1);
}

void Gfx::clear(uint8_t c) {
  memset(idx, c, sizeof idx);
  memset(em, 0, sizeof em);
}

void Gfx::blit(const Image* im, int x, int y, bool flip, int shade, int clipTop, int clipBottom) {
  if (!im) return;
  int y0 = y < 0 ? 0 : y, y1 = y + im->h > H ? H : y + im->h;
  if (y0 < clipTop) y0 = clipTop;
  if (y1 > clipBottom) y1 = clipBottom;
  int x0 = x < 0 ? 0 : x, x1 = x + im->w > W ? W : x + im->w;
  if (x0 >= x1 || y0 >= y1) return;
  const uint8_t* dk = dark[shade < 0 ? 0 : (shade > 2 ? 2 : shade)];
  for (int sy = y0; sy < y1; sy++) {
    int ry = sy - y;
    const uint8_t* row = im->px + ry * im->w;
    for (int sx = x0; sx < x1; sx++) {
      int rx = flip ? im->w - 1 - (sx - x) : sx - x;
      uint8_t c = row[rx];
      if (!c) continue;
      put(sx, sy, dk[c], im->emitAt(ry * im->w + rx));
    }
  }
}

void Gfx::blitRegion(const Image* im, int sx, int sy, int w, int h, int dx, int dy, bool flip, int shade) {
  if (!im) return;
  const uint8_t* dk = dark[shade < 0 ? 0 : (shade > 2 ? 2 : shade)];
  for (int j = 0; j < h; j++) {
    int y = dy + j;
    if (y < 0 || y >= H) continue;
    for (int i = 0; i < w; i++) {
      int x = flip ? dx + w - 1 - i : dx + i;
      if (x < 0 || x >= W) continue;
      int si = (sy + j) * im->w + sx + i;
      uint8_t c = im->px[si];
      if (c) put(x, y, dk[c], im->emitAt(si));
    }
  }
}

// Join torso and leg poses at the hip. Preserve the boot contact row and
// the rigid head, taking up suspension travel in the neck and waist.
void Gfx::blitFrame(const Image* atlas,const Frame* f,int feetX,int feetY,bool flip,
                    bool glow,int bob,int lean,int nod,const Frame* legs,bool upperOnly) {
  if(!atlas || !f) return;
  for(int row=f->oy+bob+nod;row<f->oy+f->h;++row) {
    if(upperOnly && row>=-15) break;
    int y=feetY+row;
    if((unsigned)y>=H) continue;
    const Frame* part=(legs && row>=-14)?legs:f;
    int offset=row < -26 ? bob+nod : (row < -18 ? bob : 0);
    int src=row-part->oy-offset;
    if(src<0 || src>=part->h) continue;
    int dx=row < -26 ? lean : (row < -14 ? lean*(-14-row)/12 : 0);
    int start=(part->y+src)*atlas->w+part->x;
    for(int i=0;i<part->w;++i) {
      int x=feetX+(flip?-1:1)*(part->ox+i+dx);
      if((unsigned)x>=W) continue;
      uint8_t c=atlas->px[start+i];
      if(c) put(x,y,c,glow && atlas->emitAt(start+i));
    }
  }
}

void Gfx::blitRotated(const Image* im, float cx, float cy, float px, float py, float ang) {
  if (!im) return;
  float cs = cosf(ang), sn = sinf(ang);
  float r = sqrtf((float)(im->w * im->w + im->h * im->h)) + 1;
  int x0 = (int)(cx - r), x1 = (int)(cx + r), y0 = (int)(cy - r), y1 = (int)(cy + r);
  for (int y = y0; y <= y1; y++) {
    if (y < 0 || y >= H) continue;
    for (int x = x0; x <= x1; x++) {
      if (x < 0 || x >= W) continue;
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      // inverse rotation back into the image
      int sx = (int)floorf(px + dx * cs + dy * sn);
      int sy = (int)floorf(py - dx * sn + dy * cs);
      if (sx < 0 || sy < 0 || sx >= im->w || sy >= im->h) continue;
      int si = sy * im->w + sx;
      uint8_t c = im->px[si];
      if (c) put(x, y, c, im->emitAt(si));
    }
  }
}

void Gfx::pixel(int x, int y, uint8_t c, bool emit) {
  if (x >= 0 && y >= 0 && x < W && y < H) put(x, y, c, emit);
}

void Gfx::rect(int x, int y, int w, int h, uint8_t c, bool emit) {
  int endX=x+w<W?x+w:W, endY=y+h<H?y+h:H;
  for(int j=y<0?0:y;j<endY;++j)
    for(int i=x<0?0:x;i<endX;++i) put(i,j,c,emit);
}

void Gfx::line(float x0, float y0, float x1, float y1, uint8_t c, bool emit) {
  float dx = x1 - x0, dy = y1 - y0;
  int n = (int)fmaxf(fabsf(dx), fabsf(dy));
  if (n < 1) { pixel(iround(x0), iround(y0), c, emit); return; }
  for (int i = 0; i <= n; i++) pixel(iround(x0 + dx * i / n), iround(y0 + dy * i / n), c, emit);
}

void Gfx::ambient(float level) {
  int16_t v = (int16_t)(clampf(level, 0, 2) * FULL);
  for (int y = 0; y < LH; y++)
    for (int x = 0; x < LW; x++) lm[y][x] = v;
}

void Gfx::addLight(float cx, float cy, float radius, float amount) {
  int x0=(int)clampf((cx-radius)/4,0,LW), x1=(int)clampf((cx+radius)/4+1,0,LW);
  int y0=(int)clampf((cy-radius)/4,0,LH), y1=(int)clampf((cy+radius)/4+1,0,LH);
  for(int y=y0;y<y1;++y)
    for(int x=x0;x<x1;++x) {
      float dx = x * 4 - cx, dy = y * 4 - cy;
      float d = sqrtf(dx * dx + dy * dy) / radius;
      if (d >= 1) continue;
      float k = (1 - d) * (1 - d);
      int v = lm[y][x] + (int)(amount * k * FULL);
      lm[y][x] = (int16_t)(v < 0 ? 0 : (v > 2 * FULL ? 2 * FULL : v));
    }
}

void Gfx::lightRect(int x0, int y0, int x1, int y1, float amount) {
  for (int y = 0; y < LH; y++) {
    if (y * 4 < y0 || y * 4 > y1) continue;
    for (int x = 0; x < LW; x++) {
      if (x * 4 < x0 || x * 4 > x1) continue;
      int v = lm[y][x] + (int)(amount * FULL);
      lm[y][x] = (int16_t)(v < 0 ? 0 : (v > 2 * FULL ? 2 * FULL : v));
    }
  }
}

void Gfx::tintSpan(int x0,int x1,int y,int tint) {
  if((unsigned)y>=H || (unsigned)tint>=3) return;
  if(x0<0) x0=0;
  if(x1>W) x1=W;
  uint8_t* row=idx+y*W;
  for(int x=x0;x<x1;x++) row[x]=lens[tint][row[x]];
}

void Gfx::resolve(uint16_t* fb) const {
  int fq = (int)(clampf(fade, 0, 1) * 256);
  for (int y = 0; y < H; y++) {
    const int16_t* r0 = lm[y >> 2];
    const int16_t* r1 = lm[(y >> 2) + 1];
    int fy = y & 3;
    const uint8_t* by = BAYER[y & 3];
    for (int x = 0; x < W; x++) {
      int i = y * W + x;
      int v;
      if ((em[i >> 3] >> (i & 7)) & 1) {
        v = FULL;
      } else {
        int lx = x >> 2, fx = x & 3;
        v = (r0[lx] * (4 - fx) * (4 - fy) + r0[lx + 1] * fx * (4 - fy) + r1[lx] * (4 - fx) * fy +
             r1[lx + 1] * fx * fy) >> 4;
      }
      v = (v * fq) >> 8;
      int l = (v + by[x & 3]) >> 4;
      if (l > 32) l = 32;
      fb[i] = lut[l][idx[i]];
    }
  }
}

}  // namespace rb
