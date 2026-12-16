#pragma once
#include <stdint.h>

namespace NightFace {
enum Voice : uint8_t { Greeting, Mutter, Refusal };
struct Patch { uint8_t x, y, w, h; const uint8_t* bits; };
struct Envelope { uint16_t duration, offset; };
struct Pose {
    bool blink = false, talk = false;
    uint8_t lidLevel = 0, mouthLevel = 0;
    uint8_t idleMouth = 0;   // 0 the drawn mouth, 1..idleMouths one of its redrawn variants.
};
}

#include "night_face_data.h"

namespace NightFace {
static bool changes(const Patch& patch, int x, int y) {
    x -= patch.x;
    y -= patch.y;
    if (x < 0 || x >= patch.w || y < 0 || y >= patch.h) return false;
    return patch.bits[y * ((patch.w + 7) / 8) + x / 8] & (128 >> (x & 7));
}

static inline const Patch* expressionPatch(uint8_t visitor, uint8_t expression, bool active, uint8_t level) {
    if (!active && !level) return nullptr;
    const Patch& patch = level == 1 ? partialPatches[visitor][expression] : patches[visitor][expression];
    return patch.bits ? &patch : nullptr;
}

static inline const Patch* lidPatch(uint8_t visitor, Pose pose) {
    return expressionPatch(visitor, 0, pose.blink, pose.lidLevel);
}

static inline const Patch* mouthPatch(uint8_t visitor, Pose pose) {
    if (!pose.talk && !pose.mouthLevel && pose.idleMouth) {
        const Patch& patch = idlePatches[visitor][pose.idleMouth - 1];
        return patch.bits ? &patch : nullptr;
    }
    return expressionPatch(visitor, 1, pose.talk, pose.mouthLevel);
}

static inline uint8_t voiceFrame(const Envelope& envelope, uint32_t frame) {
    return (voiceMouthLevels[envelope.offset + frame / 4] >> (2 * (frame & 3))) & 3;
}

static inline uint8_t mouthLevelAt(const Envelope& envelope, uint32_t elapsed) {
    if (elapsed >= envelope.duration) return 0;
    const uint32_t frame = elapsed / mouthFrameMs;
    const uint8_t level = voiceFrame(envelope, frame);
    if (level != 2) return level;

    constexpr uint32_t easeMs = 18;
    const uint32_t frameTime = elapsed % mouthFrameMs;
    const uint32_t nextFrameAt = (frame + 1) * mouthFrameMs;
    if (frameTime < easeMs && (!frame || voiceFrame(envelope, frame - 1) == 0)) return 1;
    if (nextFrameAt >= envelope.duration) {
        if (envelope.duration - elapsed <= easeMs) return 1;
    } else if (mouthFrameMs - frameTime <= easeMs && voiceFrame(envelope, frame + 1) == 0) {
        return 1;
    }
    return 2;
}

struct Animation {
    void reset(uint8_t visitor, uint32_t seed) {
        random = seed ^ (0x9e3779b9u * (visitor + 1));
        blinkRemaining = blinkDelay() + blinkLength;
        stopVoice();
    }

    void advance(uint32_t ms) {
        if (clip) {
            if (ms >= clip->duration - voiceAge) stopVoice();
            else voiceAge += ms;
        }
        // The resting mouth is redrawn every quarter to two thirds of a second, never the
        // same drawing twice running; mostly the variants, the plain mouth now and then.
        uint32_t left = ms;
        while (left >= mouthRemaining) {
            left -= mouthRemaining;
            const uint8_t pick = uint8_t(next() % (idleMouths + 1));
            idleMouth = pick == idleMouth ? uint8_t((pick + 1) % (idleMouths + 1)) : pick;
            mouthRemaining = 260 + next() % 380;
        }
        mouthRemaining -= left;
        while (ms >= blinkRemaining) {
            ms -= blinkRemaining;
            blinkRemaining = blinkDelay() + blinkLength;
        }
        blinkRemaining -= ms;
    }

    void speak(uint8_t visitor, Voice voice) {
        clip = &voices[visitor][voice];
        voiceAge = 0;
    }
    void stopVoice() { clip = nullptr; }

    Pose pose() const {
        uint8_t lid = 0;
        if (blinkRemaining <= blinkLength) {
            constexpr uint32_t halfLength = 36;
            lid = blinkRemaining > blinkLength - halfLength || blinkRemaining <= halfLength ? 1 : 2;
        }
        const uint8_t mouth = clip ? mouthLevelAt(*clip, voiceAge) : 0;
        return {lid != 0, mouth != 0, lid, mouth, idleMouth};
    }

private:
    static constexpr uint32_t blinkLength = 115;
    uint32_t blinkRemaining = 3000 + blinkLength, voiceAge = 0, random = 1;
    uint32_t mouthRemaining = 400;
    uint8_t idleMouth = 0;
    const Envelope* clip = nullptr;

    uint32_t next() {
        random = random * 1664525u + 1013904223u;
        return random >> 8;
    }
    uint32_t blinkDelay() {
        random = random * 1664525u + 1013904223u;
        return 3000 + random % 4001;
    }
};
}
