#pragma once
#include "input_core.h"

namespace Standby {
struct Wake {
  static constexpr uint16_t bothEyes = Controls::A | Controls::B;
  uint16_t eyes = 0;

  constexpr bool awake() const { return eyes == bothEyes; }

  constexpr bool update(uint16_t pressed, int rotarySteps) {
    const bool wasAwake = awake();
    eyes |= pressed & bothEyes;
    return wasAwake && ((pressed & Controls::Down) || rotarySteps > 0);
  }
};

// Easter egg: A A A then B B B in a row on the lock screen (more A's first are fine).
// Any other key or a turn of the dial starts the count over.
struct SongCode {
  uint8_t step = 0;  // 0..3: A presses so far; 4..5: B presses after the three A's.

  constexpr bool update(uint16_t pressed, int rotarySteps) {
    if (rotarySteps || (pressed & ~(Controls::A | Controls::B))) { step = 0; return false; }
    if (pressed & Controls::A) step = step < 3 ? step + 1 : step == 3 ? 3 : 1;
    if (pressed & Controls::B) step = step >= 3 ? step + 1 : 0;
    if (step < 6) return false;
    step = 0;
    return true;
  }
};

struct EyeMotion {
  static constexpr uint32_t duration = 285;
  uint16_t from = 0, to = 0;
  uint32_t started = 0;
  bool active = false;

  bool update(uint16_t wanted, uint32_t now) {
    bool changed = false;
    if (active && now - started >= duration) {
      from = to;
      active = false;
      changed = true;
    }
    if (!active && from != wanted) {
      to = wanted;
      started = now;
      active = true;
      changed = true;
    }
    return changed;
  }
};
}
