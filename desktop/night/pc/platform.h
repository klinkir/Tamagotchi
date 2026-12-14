// What the PC window (win32_main.cpp) gives the game (night_pc.cpp). Plain types only, so
// neither side sees the other's macros (Arduino's min/max, windows.h).
#pragma once
#include <stdint.h>

unsigned long pcMillis();
void pcDelay(unsigned long ms);                       // Also pumps the window and presents.
void pcBlit(int x, int y, const uint16_t* pixels, int w, int h);
void pcPlayPCM(const int16_t* samples, uint32_t count);
void pcTone(unsigned hz, unsigned ms);
void pcStopSound();
bool pcTakeA();
bool pcTakeB();
int pcPadX();
int pcPadY();
float pcDialDelta();                                  // 1.0 = 1/32 turn, like the console's dial.
const char* pcSavePath();
extern bool pcQuit;
