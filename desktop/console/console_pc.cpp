// The console firmware itself (src/main.cpp and everything it includes), built for a PC as
// the ESP32-P4 rev3 board. Only the hardware headers differ: desktop/console/pc/ comes first
// on the include path, so its p4_display.h / p4_hardware.h and the Arduino/ESP-IDF shims are
// used in place of the board's. Nothing in src/ or include/ is changed for the emulator.
#include <Arduino.h>
#include "../../src/main.cpp"

void emuGameMain() {
  setup();
  for (;;) loop();
}
// The frame as the panel would show it: with the game opening laid over while it plays.
const uint16_t* emuFrame() {
  static uint16_t composed[P4Display::W * P4Display::H];
  return P4Display::compose(tft.getBuffer(), composed) ? composed : tft.getBuffer();
}
bool emuPanelOn() { return tft.panelOn.load(); }
void emuMixAudio(int16_t* out, int samples) { Speaker::mix(out, samples); }
