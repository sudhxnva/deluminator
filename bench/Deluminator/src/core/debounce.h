#pragma once

#include <stdint.h>

namespace dl {

class Debouncer {
public:
    explicit Debouncer(uint32_t holdMs) : holdMs_(holdMs) {}

    void reset(bool level, uint32_t now) {
        state_ = level;
        pending_ = false;
        since_ = now;
    }

    // Returns true exactly once when raw has differed from state() for holdMs.
    bool update(bool raw, uint32_t now) {
        if (raw == state_) {
            pending_ = false;
            return false;
        }
        if (!pending_) {
            pending_ = true;
            since_ = now;
        }
        if (static_cast<uint32_t>(now - since_) >= holdMs_) {
            state_ = raw;
            pending_ = false;
            return true;
        }
        return false;
    }

    bool state() const { return state_; }

private:
    uint32_t holdMs_;
    uint32_t since_ = 0;
    bool state_ = false;
    bool pending_ = false;
};

}  // namespace dl
