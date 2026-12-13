// Small mixer: one background loop (cross-faded on change) plus short effects.
// Game code calls play/ambient from the game thread; the platform's audio thread calls mix().
#pragma once
#include "rb_pack.h"
#include <atomic>

namespace rb {

class Audio {
public:
  static constexpr int RATE = 16000;
  void init(const Pack* p) { pack = p; }
  void play(const char* name, float vol = 1.0f);
  // Background: name == nullptr fades it out. Fades take `fade` seconds.
  void ambient(const char* name, float vol = 1.0f, float fade = 0.3f);
  void ambientVolume(float vol, float fade = 0.3f);
  void stopAll();
  void pause(bool p) { paused = p; }
  float master = 0.8f;

  // Fill `n` mono samples (the console duplicates them to both channels).
  void mix(int16_t* out, int n);

private:
  struct Voice { const Sound* s = nullptr; uint32_t pos = 0; int vol = 0; };
  struct Bed { const Sound* s = nullptr; uint32_t pos = 0; float gain = 0, target = 0, step = 0; };
  const Pack* pack = nullptr;
  Voice voices[10];
  Bed bed[2];   // [0] current, [1] fading out
  std::atomic_flag lock = ATOMIC_FLAG_INIT;
  volatile bool paused = false;
  void acquire() { while (lock.test_and_set(std::memory_order_acquire)) {} }
  void release() { lock.clear(std::memory_order_release); }
};

}  // namespace rb
