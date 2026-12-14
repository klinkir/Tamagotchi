// Just enough of the ESP32 Arduino core (and the FreeRTOS bits it pulls in) for the console
// firmware on a PC. Behaviour follows the core: std::min/max, 1 ms FreeRTOS ticks, active-low
// buttons read through digitalRead.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <sstream>
#include <map>
#include <vector>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <random>
#include "emu.h"

using std::min;
using std::max;
using std::abs;
using String = std::string;
class __FlashStringHelper;
#define F(s) (s)
#ifndef ARDUINO
#define ARDUINO 100
#endif
#define PROGMEM
#define IRAM_ATTR
#define DRAM_ATTR
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define pgm_read_ptr(p) (*(void* const*)(p))
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define HIGH 1
#define LOW 0
#define INPUT 1
#define OUTPUT 3
#define INPUT_PULLUP 5
#define FALLING 2
#define RISING 1
#define CHANGE 3
#define DEC 10
#define HEX 16
#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif
#define HALF_PI 1.5707963267948966192313216916398
#define TWO_PI 6.283185307179586476925286766559
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define sq(x) ((x) * (x))

inline unsigned long millis() { return emuMillis(); }
inline unsigned long micros() { return (unsigned long)emuMicros(); }
inline void delay(unsigned long ms) { emuSleep(ms); }
inline void delayMicroseconds(unsigned) {}
inline void yield() { emuSleep(0); }

// ---- GPIO: the console's buttons are active-low inputs; outputs go nowhere ---------------
inline int emuPinBit(int pin) {
  // Order of Controls::Key: Up, Down, Left, Right, A, B, Menu, Power (see board_pins.h).
  static const int pins[8] = {4, 5, 26, 27, 33, 32, 28, 2};
  for (int i = 0; i < 8; ++i) if (pins[i] == pin) return 1 << i;
  return 0;
}
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int pin) { const int bit = emuPinBit(pin); return bit && (emuRawKeys() & bit) ? LOW : HIGH; }
inline int digitalPinToInterrupt(int p) { return p; }
inline void attachInterrupt(int, void (*)(), int) {}
inline void tone(int, unsigned, unsigned long = 0) {}
inline void noTone(int) {}

// ---- Random: esp_random() is a hardware RNG, so no fixed seed ----------------------------
inline std::mt19937& emuRng() { static std::mt19937 r{std::random_device{}()}; return r; }
inline long random(long n) { return n > 0 ? long(emuRng()() % uint32_t(n)) : 0; }
inline long random(long a, long b) { return a >= b ? a : a + random(b - a); }
inline void randomSeed(unsigned long s) { emuRng().seed(uint32_t(s)); }
inline uint32_t esp_random() { return emuRng()(); }
inline long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }

// ---- FreeRTOS -----------------------------------------------------------------------------
typedef uint32_t TickType_t;
typedef int BaseType_t;
#define portMAX_DELAY 0xffffffffu
#define portTICK_PERIOD_MS 1
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define pdPASS 1
#define pdTRUE 1
#define pdFALSE 0
inline void vTaskDelay(TickType_t ticks) { emuSleep(ticks); }
struct portMUX_TYPE { std::recursive_mutex m; };
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(mux) ((mux)->m.lock())
#define portEXIT_CRITICAL(mux) ((mux)->m.unlock())

// ---- Serial goes to build/console_log.txt (and the debugger) -----------------------------
#include "Print.h"
struct EmuSerial : Print {
  std::string line;
  void begin(unsigned long) {}
  size_t write(uint8_t c) override {
    if (c == '\n') { emuLog(line.c_str()); line.clear(); }
    else if (c != '\r') line += char(c);
    return 1;
  }
  operator bool() const { return true; }
};
inline EmuSerial Serial;

#include "esp_shim.h"
