#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include "haptics.h"

namespace {
constexpr uint32_t PwmHz = 2000;
constexpr uint8_t PwmBits = 8;

struct Step {
    bool front;
    bool back;
    uint16_t ms;
};

// Duty on steps is MinDuty; the gaps are both-off.
constexpr Step AmbiguousSteps[] = {{true, true, 120}, {false, false, 100}, {true, true, 120}};
constexpr Step EmptySteps[] = {{false, true, 300}};
constexpr Step FizzleSteps[] = {{true, false, 60}, {false, false, 60}, {true, false, 60},
                                {false, false, 60}, {true, false, 60}};

bool ready = false;
bool active = false;
bool sweep = false;
bool sweepForward = true;  // true: front to back
const Step *steps = nullptr;
uint8_t stepCount = 0;
uint8_t stepIndex = 0;
uint32_t patternStart = 0;
uint32_t stepStart = 0;
uint32_t sweepMs = 1;

uint32_t dutyFor(float s) {
    if (s <= 0.1f) return 0;
    const float pct = MinDutyPercent + s * (MaxDutyPercent - MinDutyPercent);
    return static_cast<uint32_t>((255.0f * pct) / 100.0f + 0.5f);
}

uint32_t minDuty() { return (255u * MinDutyPercent + 50) / 100; }

void write(uint32_t front, uint32_t back) {
    if (!ready) return;
    ledcWrite(FrontMotorPin, front);
    ledcWrite(BackMotorPin, back);
}

void applyStep() {
    const Step &s = steps[stepIndex];
    write(s.front ? minDuty() : 0, s.back ? minDuty() : 0);
}
}  // namespace

bool hapticsBegin() {
    // Drive low first so D6 (UART TX at boot) and D7 never float the enables.
    pinMode(FrontMotorPin, OUTPUT);
    pinMode(BackMotorPin, OUTPUT);
    digitalWrite(FrontMotorPin, LOW);
    digitalWrite(BackMotorPin, LOW);
    ready = ledcAttach(FrontMotorPin, PwmHz, PwmBits) && ledcAttach(BackMotorPin, PwmHz, PwmBits);
    write(0, 0);
    active = false;
    return ready;
}

void hapticsPlay(HapticPattern p, uint32_t durationMs, uint32_t now) {
    if (!ready) return;
    patternStart = stepStart = now;
    stepIndex = 0;
    active = true;
    sweep = false;
    switch (p) {
    case HapticPattern::CaptureSweep:
    case HapticPattern::ReleaseSweep:
        sweep = true;
        sweepForward = p == HapticPattern::CaptureSweep;
        sweepMs = durationMs ? durationMs : 1;
        hapticsUpdate(now);
        return;
    case HapticPattern::Ambiguous:
        steps = AmbiguousSteps;
        stepCount = sizeof(AmbiguousSteps) / sizeof(Step);
        break;
    case HapticPattern::Empty:
        steps = EmptySteps;
        stepCount = sizeof(EmptySteps) / sizeof(Step);
        break;
    case HapticPattern::Fizzle:
        steps = FizzleSteps;
        stepCount = sizeof(FizzleSteps) / sizeof(Step);
        break;
    }
    applyStep();
}

void hapticsUpdate(uint32_t now) {
    if (!active) return;
    if (sweep) {
        const uint32_t elapsed = now - patternStart;
        if (elapsed >= sweepMs) {
            hapticsStop();
            return;
        }
        const float t = static_cast<float>(elapsed) / static_cast<float>(sweepMs);
        const uint32_t src = dutyFor(1.0f - t);
        const uint32_t dst = dutyFor(t);
        if (sweepForward) {
            write(src, dst);
        } else {
            write(dst, src);
        }
        return;
    }
    while (active && now - stepStart >= steps[stepIndex].ms) {
        stepStart += steps[stepIndex].ms;
        if (++stepIndex >= stepCount) {
            hapticsStop();
            return;
        }
        applyStep();
    }
}

void hapticsStop() {
    active = false;
    write(0, 0);
}

#endif  // DELUMINATOR_WAND
