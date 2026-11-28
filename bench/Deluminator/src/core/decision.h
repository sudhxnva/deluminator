#pragma once

#include <stdint.h>

#include "stack.h"

namespace dl {

enum class Outcome : uint8_t { Capture, Release, Merge, EmptyCue };

inline Outcome decide(bool lampLit, const LightStack &stack, bool giveHeld) {
    if (lampLit) {
        if (stack.full()) return Outcome::Merge;
        if (!giveHeld) return Outcome::Capture;
        return stack.empty() ? Outcome::EmptyCue : Outcome::Merge;
    }
    return stack.empty() ? Outcome::EmptyCue : Outcome::Release;
}

}  // namespace dl
