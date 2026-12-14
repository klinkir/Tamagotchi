#pragma once
// The link between the firmware (built as if for the ESP32-P4) and the Windows side (emu_win32.cpp).
#include <cstdint>
#include <cstddef>
namespace Emu {
// Time since the emulator started.
uint32_t millis();
uint32_t micros();
void sleepMs(uint32_t ms);
// Board pins: true while the key mapped to that GPIO is held.
bool pinLow(int pin);
// Raw AS5600 angle, 0..4095 per turn, driven by Q/E and the mouse wheel.
uint16_t dialAngle();
uint32_t random32();
void seed(uint32_t s);
// A FreeRTOS task becomes a detached thread.
void startThread(void(*fn)(void*),void* arg);
// The 320x240 RGB565 frame the window shows, and the panel power (sleep = black).
// compose, when given, may lay something over the frame for the window (true = use out).
void attachFrame(const uint16_t* frame,bool(*compose)(const uint16_t* frame,uint16_t* out)=nullptr);
void panelOn(bool on);
// Sound: called by the emulated speaker; fills 16 kHz mono samples.
void startAudio(void(*fill)(int16_t* out,int count));
// Deep sleep: the window goes dark until POWER is pressed, then the program starts again.
[[noreturn]] void deepSleep();
// True when this run is a wake from deep sleep (powerOnGate checks how long POWER is held).
bool wokeFromDeepSleep();
// Folder next to the .exe, with a trailing backslash.
const char* homeDir();
void debugText(const char* s);
}
