#pragma once

#include <stdint.h>

namespace dl {

class Debouncer {
public:
    explicit Debouncer(uint32_t holdMs) : riseMs_(holdMs), fallMs_(holdMs) {}
    // riseMs: hold before a change to true is accepted; fallMs: before a change to false.
    Debouncer(uint32_t riseMs, uint32_t fallMs) : riseMs_(riseMs), fallMs_(fallMs) {}

    void reset(bool level, uint32_t now) {
        state_ = level;
        pending_ = false;
        since_ = now;
    }

    // Returns true exactly once when raw has differed from state() for the hold in that direction.
    bool update(bool raw, uint32_t now) {
        if (raw == state_) {
            pending_ = false;
            return false;
        }
        if (!pending_) {
            pending_ = true;
            since_ = now;
        }
        if (static_cast<uint32_t>(now - since_) >= (raw ? riseMs_ : fallMs_)) {
            state_ = raw;
            pending_ = false;
            return true;
        }
        return false;
    }

    bool state() const { return state_; }

private:
    uint32_t riseMs_;
    uint32_t fallMs_;
    uint32_t since_ = 0;
    bool state_ = false;
    bool pending_ = false;
};

}  // namespace dl
