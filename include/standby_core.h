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
