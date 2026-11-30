#pragma once
#include <stdint.h>

namespace NightFace {
enum Voice : uint8_t { Greeting, Mutter, Refusal };
struct Patch { uint8_t x, y, w, h; const uint8_t* bits; };
struct Envelope { uint16_t duration; uint32_t mouth; };
struct Pose { bool blink = false, talk = false; };
}

#include "night_face_data.h"

namespace NightFace {
static bool changes(const Patch& patch, int x, int y) {
    x -= patch.x;
    y -= patch.y;
    if (x < 0 || x >= patch.w || y < 0 || y >= patch.h) return false;
    return patch.bits[y * ((patch.w + 7) / 8) + x / 8] & (128 >> (x & 7));
}

struct Animation {
    void reset(uint8_t visitor, uint32_t seed) {
        random = seed ^ (0x9e3779b9u * (visitor + 1));
        elapsed = 0;
        blinkAt = blinkDelay();
        clip = nullptr;
    }

    void advance(uint32_t ms) {
        elapsed += ms;
        if (elapsed >= blinkAt + blinkLength) blinkAt = elapsed + blinkDelay();
        if (clip && elapsed - voiceAt >= clip->duration) stopVoice();
    }

    void speak(uint8_t visitor, Voice voice) {
        clip = &voices[visitor][voice];
        voiceAt = elapsed;
    }
    void stopVoice() { clip = nullptr; }

    Pose pose() const {
        return {elapsed >= blinkAt, clip && ((clip->mouth >> ((elapsed - voiceAt) / 100)) & 1u)};
    }

private:
    static constexpr uint32_t blinkLength = 115;
    uint32_t elapsed = 0, blinkAt = 3000, voiceAt = 0, random = 1;
    const Envelope* clip = nullptr;

    uint32_t blinkDelay() {
        random = random * 1664525u + 1013904223u;
        return 3000 + random % 4001;
    }
};
}
