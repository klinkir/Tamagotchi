// The boundary between the console firmware (built in console_pc.cpp) and the Windows shell
// (win32_main.cpp). Plain types only, so neither side sees the other's macros: Arduino's
// min/max/delay on one side, windows.h on the other.
#pragma once
#include <stdint.h>

// ---- Provided by the shell (win32_main.cpp) ----------------------------------------------
unsigned long emuMillis();            // Console time since boot, scaled by --speed.
uint64_t emuMicros();
void emuSleep(unsigned long ms);      // Game thread only. 0 just yields.
uint16_t emuRawKeys();                // Controls::Key bits held right now (1 = pressed).
int32_t emuDialRaw();                 // AS5600 angle as a running total, 4096 units per turn.
void emuTilt(float* x, float* y, float* z);   // Accelerometer, m/s^2.
[[noreturn]] void emuDeepSleep();     // Power off: the console reboots when POWER is pressed.
void emuLightSleep();                 // Returns when POWER is down.
bool emuWokeFromDeepSleep();
#include <stdio.h>
FILE* emuOpenData(const char* name, const char* mode);   // Saves: next to the exe.
bool emuReplaceData(const char* from, const char* to);   // Atomic rename over.
FILE* emuOpenSd(const char* path, const char* mode);     // "/tamagotchi/x.tgr" in the sdcard/ folder.
bool emuSdPresent();
void emuLog(const char* text);

// ---- Provided by the firmware side (console_pc.cpp) --------------------------------------
void emuGameMain();                   // setup(); then loop() forever.
const uint16_t* emuFrame();           // 320x240 RGB565, read by the shell to present.
bool emuPanelOn();                    // False while the panel sleeps (screen black).
void emuMixAudio(int16_t* out, int samples);  // 16 kHz mono, called on the audio thread.
