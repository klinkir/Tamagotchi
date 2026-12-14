// Night Visitors on a PC: the console's own game code (include/night_*.h), unchanged, built as
// the P4 version with the board's display, speaker and controls replaced by the PC window.
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Preferences.h>

#define REAL_P4 1        // Take the P4 paths: recorded voices, the dial, the D-pad.
#define BUZZER 0

// ---- The console pieces the game uses, backed by the window -----------------------------
struct PcDisplay {
  void drawRGBBitmap(int x, int y, const uint16_t* p, int w, int h) { pcBlit(x, y, p, w, h); }
};
static PcDisplay tft;
namespace Speaker {
static void playPCM(const int16_t* s, uint32_t n) { pcPlayPCM(s, n); }
}
namespace Hardware {
struct Snapshot { int x = 0, y = 0; };
static Snapshot snapshot() { Snapshot s; s.x = pcPadX(); s.y = pcPadY(); return s; }
static float dialDelta() { return pcDialDelta(); }
}
static bool& gamesMenuRequested = pcQuit;   // Closing the window leaves like the games menu does.
static void gameTone(int, unsigned hz, unsigned ms = 0) { pcTone(hz, ms); }
static void gameNoTone(int) { pcStopSound(); }
static bool confirmClick() { return pcTakeA(); }
static bool backClick() { return pcTakeB(); }
static int encDelta() { return 0; }

#include "game_memory.h"
#include "night_game.h"

void pcRunGame() { runNightVisitors(); }
