#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include "../core/stack.h"
#include "../radio.h"
#include "audio.h"
#include "cues.h"
#include "flow.h"
#include "haptics.h"
#include "inputs.h"
#include "ir_tx.h"
#include "strip.h"

namespace {
bool giveSimHeld = false;

const char *cueName(Cue c) {
    switch (c) {
    case Cue::CaptureWhoosh: return "CaptureWhoosh";
    case Cue::ReleaseWhoosh: return "ReleaseWhoosh";
    case Cue::Ambiguous: return "Ambiguous";
    case Cue::Empty: return "Empty";
    case Cue::Fizzle: return "Fizzle";
    }
    return "?";
}

void printStatus() {
    const dl::LightStack &stack = flowStack();
    Serial.printf("[WAND] state %s, cap %s (%s), give %s (%s), stack %u/%u, strip %s\n", flowStateName(),
                  inputsCapOpen() ? "open" : "closed", inputsCapSimulated() ? "sim" : "hall",
                  inputsGiveHeld() ? "held" : "released", inputsGiveSimulated() ? "sim" : "button", stack.count(),
                  dl::LightStack::kCapacity, stripBusy() ? "animating" : "idle");
    for (uint8_t i = 0; i < stack.sideCount(); ++i) {
        const dl::Rgb c = stack.side(i);
        Serial.printf("[WAND]   slot %u (%u,%u,%u)\n", i, c.r, c.g, c.b);
    }
    if (stack.tipLit()) {
        const dl::Rgb c = stack.tip();
        Serial.printf("[WAND]   tip (%u,%u,%u)\n", c.r, c.g, c.b);
    } else {
        Serial.println("[WAND]   tip dark");
    }
}

void handleInput() {
    while (Serial.available()) {
        const int c = Serial.read();
        const uint32_t now = millis();
        if (c == '?') {
            Serial.println("[WAND] ? help, s status, o/c simulate cap open/closed, g toggle simulated give, "
                           "h hardware inputs, t start frame-count trial, x stop trial, r reset wand, "
                           "R reset wand and all lamps");
        } else if (c == 's') {
            printStatus();
        } else if (c == 'o' || c == 'c') {
            if (!inputsCapSimulated()) Serial.println("[CAP] Source: simulation");
            inputsSimulateCap(c == 'o');
        } else if (c == 'g') {
            if (!inputsGiveSimulated()) Serial.println("[GIVE] Source: simulation");
            giveSimHeld = !giveSimHeld;
            inputsSimulateGive(giveSimHeld);
        } else if (c == 'h') {
            inputsUseHardware();
            giveSimHeld = false;
            Serial.println("[CAP] Source: hall sensor");
            Serial.println("[GIVE] Source: button");
        } else if (c == 't') {
            flowTrialStart(now);
        } else if (c == 'x') {
            flowTrialStop();
        } else if (c == 'r' || c == 'R') {
            hapticsStop();
            flowReset(c == 'R', now);
        }
    }
}
}  // namespace

// Feedback hook for every cue: sound and haptics.
void playCue(Cue c) {
    Serial.printf("[CUE] %s\n", cueName(c));
    audioPlay(c);
    const uint32_t now = millis();
    switch (c) {
    case Cue::CaptureWhoosh: hapticsPlay(HapticPattern::CaptureSweep, LampFadeMs + FlightGapMs + TipFadeMs, now); break;
    case Cue::ReleaseWhoosh: hapticsPlay(HapticPattern::ReleaseSweep, LampFadeMs + FlightGapMs + TipFadeMs, now); break;
    case Cue::Ambiguous: hapticsPlay(HapticPattern::Ambiguous, 0, now); break;
    case Cue::Empty: hapticsPlay(HapticPattern::Empty, 0, now); break;
    case Cue::Fizzle: hapticsPlay(HapticPattern::Fizzle, 0, now); break;
    }
}

void setup() {
    hapticsBegin();  // first: both motor enables low before anything else touches D6/D7
    Serial.begin(115200);
    delay(250);
    Serial.println("[WAND] Deluminator wand booting");
    Serial.println("[HAPTIC] Ready on D7 (front) / D6 (back). Keep motor power disconnected during uploads (D6 is UART TX at boot).");
    if (!audioBegin()) Serial.println("[AUDIO] I2S unavailable");
    inputsBegin();
    stripBegin();
    irTxBegin();
    if (!radioBegin()) Serial.println("[WAND] Warning: radio failed, running without it");
    flowBegin(millis());
    printStatus();
    Serial.println("[WAND] Send ? for commands.");
}

void loop() {
    handleInput();
    const uint32_t now = millis();

    static bool lastGive = inputsGiveHeld();
    const CapEvent ev = inputsPollCap(now);
    if (ev == CapEvent::Opened) {
        Serial.println("[CAP] Opened");
    } else if (ev == CapEvent::Closed) {
        Serial.println("[CAP] Closed");
    }
    const bool give = inputsGiveHeld();
    if (give != lastGive) {
        lastGive = give;
        Serial.println(give ? "[GIVE] held" : "[GIVE] released");
    }

    flowUpdate(ev, now);
    hapticsUpdate(millis());
    delay(1);
}

#endif  // DELUMINATOR_WAND
