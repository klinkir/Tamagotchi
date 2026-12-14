// Just enough of Arduino for Adafruit GFX and the Night Visitors code on a PC.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <string>
#include <sstream>
#include <map>
#include <vector>
#include <fstream>
#include <random>
#include "platform.h"
using String = std::string;
class __FlashStringHelper {};
#ifndef ARDUINO
#define ARDUINO 100
#endif
#define PROGMEM
#define IRAM_ATTR
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define constrain(x, a, b) ((x) < (a) ? (a) : ((x) > (b) ? (b) : (x)))
#define HIGH 1
#define LOW 0
#define PI 3.14159265358979323846
#define DEG_TO_RAD 0.017453292519943295
inline float radians(float a) { return a * float(DEG_TO_RAD); }
inline unsigned long millis() { return pcMillis(); }
inline void delay(unsigned long ms) { pcDelay(ms); }
inline std::mt19937& pcRng() { static std::mt19937 r{std::random_device{}()}; return r; }
inline long random(long n) { return n > 0 ? long(pcRng()() % uint32_t(n)) : 0; }
inline long random(long a, long b) { return a + random(b - a); }
