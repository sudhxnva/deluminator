#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include "../core/debounce.h"
#include "inputs.h"

namespace {
dl::Debouncer hall(CapOpenHoldMs, CapCloseHoldMs);  // state = cap open
dl::Debouncer button(DebounceMs);  // state = held
bool capSim = false;
bool capSimOpen = false;
bool giveSim = false;
bool giveSimHeld = false;
bool capReported = false;

bool readHall() { return digitalRead(HallPin) == CapOpenLevel; }
bool readButton() { return digitalRead(GiveButtonPin) == LOW; }
}  // namespace

void inputsBegin() {
    pinMode(HallPin, INPUT_PULLUP);
    pinMode(GiveButtonPin, INPUT_PULLUP);
    const uint32_t now = millis();
    hall.reset(readHall(), now);
    button.reset(readButton(), now);
    capReported = hall.state();
    capSim = giveSim = false;
}

CapEvent inputsPollCap(uint32_t now) {
    hall.update(readHall(), now);
    button.update(readButton(), now);
    const bool open = inputsCapOpen();
    if (open == capReported) return CapEvent::None;
    capReported = open;
    return open ? CapEvent::Opened : CapEvent::Closed;
}

bool inputsCapRaw() { return capSim ? capSimOpen : readHall(); }

bool inputsCapOpen() { return capSim ? capSimOpen : hall.state(); }

bool inputsGiveHeld() { return giveSim ? giveSimHeld : button.state(); }

void inputsSimulateCap(bool open) {
    capSim = true;
    capSimOpen = open;
}

void inputsSimulateGive(bool held) {
    giveSim = true;
    giveSimHeld = held;
}

void inputsUseHardware() { capSim = giveSim = false; }

bool inputsGiveSimulated() { return giveSim; }
bool inputsCapSimulated() { return capSim; }

#endif  // DELUMINATOR_WAND
