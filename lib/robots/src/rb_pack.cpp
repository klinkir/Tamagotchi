#include "rb_pack.h"
#include <stdio.h>
#include <stdlib.h>

namespace rb {

bool Pack::load(Platform& p, const char* path) {
  if (!p.readFile(path, &data, &size) || size < 12 || memcmp(data, "RBP1", 4) != 0) return false;
  uint32_t n, nc;
  memcpy(&n, data + 4, 4);
  memcpy(&nc, data + 8, 4);
  if (nc > 256) return false;
  nColors = (int)nc;
  memcpy(rgb, data + 12, nc * 3);
  size_t head = 12 + nc * 3;
  head += (4 - head % 4) % 4;
  if (head > size || n > (size - head) / sizeof(Entry)) return false;   // table inside the file
  entries = (const Entry*)(data + head);
  count = (int)n;
  for (int i = 0; i < count; i++) {
    const Entry& e = entries[i];
    if (e.off > size || e.len > size - e.off || e.name[sizeof e.name - 1]) return false;
    const uint8_t* b = data + e.off;
    if (e.type == 1 && nImages < MAXIMG) {
      Image& im = images[nImages];
      uint16_t hdr[4];
      memcpy(hdr, b, 8);
      im.w = hdr[0]; im.h = hdr[1];
      im.px = b + 8;
      im.emit = (hdr[2] & 1) ? b + 8 + im.w * im.h : nullptr;
      imageNames[nImages++] = e.name;
    } else if (e.type == 2 && nSounds < MAXSND) {
      uint32_t ns;
      memcpy(&ns, b, 4);
      sounds[nSounds].n = ns;
      sounds[nSounds].s = (const int16_t*)(b + 8);
      soundNames[nSounds++] = e.name;
    } else if (e.type == 3) {
      uint32_t nf;
      memcpy(&nf, b, 4);
      frames = (const Frame*)(b + 4);
      frameCount = (int)nf;
    }
  }
  static_assert(sizeof(Frame) == 52, "frame record layout");
  return true;
}

const Image* Pack::image(const char* name) const {
  for (int i = 0; i < nImages; i++) if (!strcmp(imageNames[i], name)) return &images[i];
  return nullptr;
}

const Sound* Pack::sound(const char* name) const {
  for (int i = 0; i < nSounds; i++) if (!strcmp(soundNames[i] + 4, name)) return &sounds[i];
  return nullptr;
}

const Frame* Pack::frame(const char* name) const {
  for (int i = 0; i < frameCount; i++) if (!strncmp(frames[i].name, name, 15)) return &frames[i];
  return nullptr;
}

uint8_t Pack::nearest(int r, int g, int b) const {
  int best = 1, bd = 1 << 30;
  for (int i = 1; i < nColors; i++) {
    int dr = rgb[i][0] - r, dg = rgb[i][1] - g, db = rgb[i][2] - b;
    int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
    if (d < bd) { bd = d; best = i; }
  }
  return (uint8_t)best;
}

}  // namespace rb
