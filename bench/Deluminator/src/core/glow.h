#pragma once

#include <stdint.h>

namespace dl {

// Off: dark. Steady: the cap is physically open but not yet confirmed. Breathe: searching.
enum class GlowMode : uint8_t { Off, Steady, Breathe };

// Brightness of the dim white tip glow. The level follows its target but never moves faster than
// one full fade (0 to peak in fadeMs), so turning on, turning off and switching between modes all
// fade instead of jumping. Breathing starts at the peak so it carries on from a steady glow.
class TipGlow {
public:
    TipGlow(uint8_t peak, uint32_t fadeMs, uint32_t periodMs)
        : peak_(peak), fadeMs_(fadeMs ? fadeMs : 1), period_(periodMs ? periodMs : 2) {}

    void reset() {
        levelM_ = 0;
        started_ = false;
        breathing_ = false;
    }

    // Returns the output level, 0..peak.
    uint8_t update(GlowMode mode, uint32_t now) {
        const uint32_t dt = started_ ? static_cast<uint32_t>(now - last_) : 0;
        started_ = true;
        last_ = now;

        if (mode == GlowMode::Breathe && !breathing_) breathStart_ = now;
        breathing_ = mode == GlowMode::Breathe;

        const uint32_t peakM = static_cast<uint32_t>(peak_) * 1000;
        uint32_t target = 0;
        if (mode == GlowMode::Steady) {
            target = peakM;
        } else if (mode == GlowMode::Breathe) {
            const uint32_t half = period_ / 2;
            const uint32_t phase = (static_cast<uint32_t>(now - breathStart_) + half) % period_;
            const uint32_t tri = phase < half ? phase : period_ - phase;
            target = static_cast<uint32_t>(static_cast<uint64_t>(tri) * peakM / half);
        }

        const uint64_t maxStep = static_cast<uint64_t>(dt) * peakM / fadeMs_;
        if (target > levelM_) {
            levelM_ = target - levelM_ <= maxStep ? target : levelM_ + static_cast<uint32_t>(maxStep);
        } else {
            levelM_ = levelM_ - target <= maxStep ? target : levelM_ - static_cast<uint32_t>(maxStep);
        }
        return static_cast<uint8_t>(levelM_ / 1000);
    }

private:
    uint8_t peak_;
    uint32_t fadeMs_;
    uint32_t period_;
    uint32_t levelM_ = 0;  // level x 1000
    uint32_t last_ = 0;
    uint32_t breathStart_ = 0;
    bool started_ = false;
    bool breathing_ = false;
};

}  // namespace dl
