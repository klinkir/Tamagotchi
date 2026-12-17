#pragma once
// The emulator's stand-in for include/p4_hardware.h (+ p4_audio.h, p4_resources.h): the same
// Hardware, Speaker and Resources namespaces. The input worker is the console's own logic
// (Controls::Debounce, Controls::Angle, key repeat, the release gate), run on a PC thread
// over the window's keyboard instead of GPIOs and the AS5600. Keep in step with those files.
#include "input_core.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <cstdio>

// ---------------------------------------------------------------- Speaker (ES8311 over I2S)
namespace Speaker {
static std::atomic<int> hz{0}, volume{60};
static std::atomic<uint32_t> until{0};
static std::atomic<bool> muted{false}, paused{false}, parked{false};
static bool ready = false;
static std::mutex pcmLock;
static const int16_t* clip = nullptr;
static uint32_t clipCount = 0, clipOffset = 0;
static uint32_t phase = 0;
static int clipGain = 100;
static void playPCM(const int16_t* samples, uint32_t count, int gain = 100) {
  std::lock_guard<std::mutex> g(pcmLock); clip = samples; clipCount = count; clipOffset = 0; clipGain = gain;
}
// What the console's speaker task sends, 64 samples at a time; called by the audio thread.
static void mix(int16_t* out, int samples) {
  for (int at = 0; at < samples; at += 64) {
    const int block = samples - at < 64 ? samples - at : 64;
    int f = hz.load(); const uint32_t end = until.load();
    if (end && int32_t(emuMillis() - end) >= 0) { hz = 0; f = 0; }
    uint32_t length = 0; const int16_t* chunk = nullptr;
    {
      std::lock_guard<std::mutex> g(pcmLock);
      if (!paused && clipOffset < clipCount) { length = std::min(uint32_t(block), clipCount - clipOffset); chunk = clip + clipOffset; clipOffset += length; }
    }
    if (paused || muted || volume == 0 || (!length && f <= 0)) { memset(out + at, 0, block * 2); parked = paused.load(); continue; }
    parked = false;
    const uint32_t step = uint32_t((uint64_t(f) << 32) / 16000);
    const int v = volume.load();
    for (int n = 0; n < block; n++) {
      phase += step;
      const float angle = phase * (6.28318530718f / 4294967296.0f);
      out[at + n] = chunk ? (n < int(length) ? int16_t(std::max(-32767, std::min(32767, int(chunk[n]) * v / 100 * clipGain / 100))) : 0) : int16_t(sinf(angle) * v * 100);
    }
  }
}
static void begin() { ready = true; }
static void tone(unsigned frequency, unsigned duration) { if (!ready) return; until = duration ? millis() + duration : 0; hz = int(frequency); }
static void stop() { hz = 0; playPCM(nullptr, 0); }
static void suspend() { if (!ready) return; paused = true; }
static void resume() { if (!ready) return; paused = false; }
}  // namespace Speaker

// ---------------------------------------------------------------- Resources (SD card)
namespace Resources {
static bool mounted = false;
static uint32_t crc(const uint8_t* p, size_t n) { uint32_t c = 0xffffffff; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xedb88320u & -(c & 1)); } return ~c; }
static void begin() { mounted = emuSdPresent(); }
static void suspend() { mounted = false; }
// A complete resource is validated before publishing its pointer; the built-in copy otherwise.
static void* load(const char* name, const void* fallback, size_t size) {
  void* out = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!out) return nullptr;
  bool valid = false;
  if (mounted) {
    if (FILE* f = emuOpenSd(name, "rb")) {
      uint32_t header[3];
      fseek(f, 0, SEEK_END); const long length = ftell(f); fseek(f, 0, SEEK_SET);
      if (length == long(size + 12) && fread(header, 4, 3, f) == 3 && header[0] == 0x31524754 && header[1] == size && fread(out, 1, size, f) == size)
        valid = crc((uint8_t*)out, size) == header[2];
      fclose(f);
    }
    if (!valid) Serial.printf("SD: %s missing or damaged, built-in copy used\n", name);
  }
  if (!valid) memcpy(out, fallback, size);
  return out;
}
}  // namespace Resources

// ---------------------------------------------------------------- Hardware (input worker)
namespace Hardware {
struct Snapshot { uint16_t held = 0; uint16_t angle = 0; float degrees = 0, speed = 0; int8_t x = 0, y = 0; bool magnet = false; sensors_event_t accel = {}, gyro = {}, temp = {}; };
static Snapshot state;
static std::recursive_mutex lock;
static uint8_t presses[8] = {}; static int32_t dial = 0, nav = 0; static bool gate = true;
static std::atomic<bool> pause{false}, parked{false};
static bool running = false;
static uint16_t rawKeys() { return emuRawKeys(); }
static Snapshot snapshot() { std::lock_guard<std::recursive_mutex> g(lock); return state; }
static bool take(uint16_t key) { int i = 0; while ((1u << i) != key && i < 7) i++; std::lock_guard<std::recursive_mutex> g(lock); bool v = presses[i] > 0; if (v) --presses[i]; return v; }
static void clear() { std::lock_guard<std::recursive_mutex> g(lock); memset(presses, 0, sizeof(presses)); dial = nav = 0; gate = true; }
static int menuDelta(bool useDpad = true) { std::lock_guard<std::recursive_mutex> g(lock); int d = dial / 128; dial -= d * 128; if (useDpad) d += nav; nav = 0; return d; }
static float dialDelta() { std::lock_guard<std::recursive_mutex> g(lock); float d = dial / 128.0f; dial = nav = 0; return d; }
static bool readAngle(uint16_t& angle) { angle = uint16_t(emuDialRaw()) & 4095; return true; }
static void task() {
  Controls::Debounce keys; Controls::Angle angle; uint32_t sensorAt = 0, angleAt = 0, repeatAt = 0; int previousDir = 0;
  for (;;) {
    if (pause) { parked = true; emuSleep(1); continue; }
    parked = false;
    uint32_t now = millis(); uint16_t raw = rawKeys(), edge = keys.update(raw, now);
    int dir = keys.y() ? keys.y() : keys.x(); int step = 0;
    if (dir != previousDir) { previousDir = dir; repeatAt = now + 400; step = dir; }
    else if (dir && int32_t(now - repeatAt) >= 0) { step = dir; repeatAt = now + 120; }
    {
      std::lock_guard<std::recursive_mutex> g(lock);
      state.held = keys.held; state.x = keys.x(); state.y = keys.y();
      if (gate) { if (!raw && !keys.held) gate = false; }
      else { for (int i = 0; i < 8; i++) if ((edge & (1u << i)) && presses[i] < 8) presses[i]++; nav += step; }
    }
    if (now - angleAt >= 4) {
      angleAt = now; uint16_t value; bool ok = readAngle(value); int d = 0;
      if (ok) d = angle.update(value, now); else angle.disconnect();
      std::lock_guard<std::recursive_mutex> g(lock);
      state.magnet = ok; state.angle = angle.raw; state.degrees = angle.angleDegrees(); state.speed = angle.speed; if (!gate) dial += d;
    }
    if (mpuOk && now - sensorAt >= 20) {
      sensorAt = now; sensors_event_t a, g, t; mpu.getEvent(&a, &g, &t);
      std::lock_guard<std::recursive_mutex> l(lock); state.accel = a; state.gyro = g; state.temp = t;
    }
    emuSleep(1);
  }
}
static void begin() {
  Resources::begin(); Speaker::begin();
  std::thread(task).detach();
  running = true;
}
static void suspend() { if (running) { pause = true; while (!parked.load()) emuSleep(1); } Speaker::suspend(); }
static void resume() { Speaker::resume(); clear(); pause = false; }
}  // namespace Hardware
