#include "rb_audio.h"

namespace rb {

void Audio::play(const char* name, float vol) {
  const Sound* s = pack ? pack->sound(name) : nullptr;
  if (!s || vol <= 0) return;
  acquire();
  int best = 0;
  uint32_t oldest = 0;
  for (int i = 0; i < 10; i++) {
    if (!voices[i].s) { best = i; break; }
    if (voices[i].pos > oldest) { oldest = voices[i].pos; best = i; }
  }
  voices[best].s = s;
  voices[best].pos = 0;
  voices[best].vol = (int)(clampf(vol, 0, 2) * 256);
  release();
}

void Audio::ambient(const char* name, float vol, float fade) {
  const Sound* s = name && pack ? pack->sound(name) : nullptr;
  acquire();
  float steps = fade > 0.001f ? fade * RATE : 1;
  if (s && bed[0].s == s) {
    bed[0].target = vol;
    bed[0].step = (vol - bed[0].gain) / steps;
  } else {
    bed[1] = bed[0];
    bed[1].target = 0;
    bed[1].step = -bed[1].gain / steps;
    bed[0] = Bed();
    if (s) {
      bed[0].s = s;
      bed[0].target = vol;
      bed[0].step = vol / steps;
    }
  }
  release();
}

void Audio::ambientVolume(float vol, float fade) {
  acquire();
  float steps = fade > 0.001f ? fade * RATE : 1;
  bed[0].target = vol;
  bed[0].step = (vol - bed[0].gain) / steps;
  release();
}

void Audio::stopAll() {
  acquire();
  for (auto& v : voices) v.s = nullptr;
  bed[0] = Bed();
  bed[1] = Bed();
  release();
}

void Audio::mix(int16_t* out, int n) {
  acquire();
  int m = (int)(master * 256);
  for (int i = 0; i < n; i++) {
    int32_t acc = 0;
    for (auto& b : bed) {
      if (!b.s) continue;
      if (b.step != 0) {
        b.gain += b.step;
        if ((b.step > 0 && b.gain >= b.target) || (b.step < 0 && b.gain <= b.target)) {
          b.gain = b.target;
          b.step = 0;
        }
      }
      if (!paused) {
        acc += (int32_t)(b.s->s[b.pos] * b.gain);
        if (++b.pos >= b.s->n) b.pos = 0;
      }
    }
    if (bed[1].s && bed[1].gain <= 0 && bed[1].step == 0) bed[1].s = nullptr;
    if (!paused)
      for (auto& v : voices) {
        if (!v.s) continue;
        acc += (v.s->s[v.pos] * v.vol) >> 8;
        if (++v.pos >= v.s->n) v.s = nullptr;
      }
    acc = (acc * m) >> 8;
    out[i] = (int16_t)(acc > 32767 ? 32767 : (acc < -32768 ? -32768 : acc));
  }
  release();
}

}  // namespace rb
