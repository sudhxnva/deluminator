#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include "../core/stack.h"
#include "../core/protocol.h"
#include "../core/wand_logic.h"
#include "../radio.h"
#include "../store.h"
#include "inputs.h"
#include "ir_tx.h"
#include "strip.h"

namespace {
constexpr const char *StackKey = "stack";

dl::LightStack stack;
bool pendingTake = false;  // debug '-': take the tip once the raise finishes
bool giveSimHeld = false;
uint8_t debugIndex = 0;
dl::Selector selector(FrameMargin);
bool trial = false;

void startAttempt(uint32_t now) {
    attemptStart(now);
    selector.begin(attemptSession());
}

void logTrial() {
    Serial.printf("[TRIAL] session %u:", attemptSession());
    for (uint8_t i = 0; i < selector.replyCount(); ++i) {
        const dl::HelloMsg &m = selector.reply(i);
        Serial.printf("%s L%02u f=%u w=%u", i ? "," : "", m.h.lamp, m.framesHeard, m.weakestLevel);
    }
    const dl::PickResult r = selector.result();
    if (r.kind == dl::Pick::Selected) {
        Serial.printf(" -> SELECTED L%02u\n", r.hello.h.lamp);
    } else {
        Serial.println(r.kind == dl::Pick::Ambiguous ? " -> AMBIGUOUS" : " -> NONE");
    }
}

void drainRadio() {
    RadioPacket p;
    while (radioReceive(p)) {
        dl::MsgType type;
        if (!dl::peekType(p.data, p.len, type)) continue;
        switch (type) {
        case dl::MsgType::Hello: {
            dl::HelloMsg hello;
            if (attemptOpen() && dl::parseMsg(p.data, p.len, hello) && selector.add(hello, p.mac)) {
                radioEnsurePeer(p.mac);
            }
            break;
        }
        // Task 8: case dl::MsgType::StartAck handled here.
        default:
            break;
        }
    }
}

constexpr dl::Rgb DebugPalette[] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 120, 0}, {255, 0, 200}, {0, 220, 220}};

void saveStack() {
    const dl::StackRecord rec = stack.toRecord();
    if (!storeSave(StackKey, rec)) Serial.println("[WAND] Warning: could not save stack");
}

void printStatus() {
    Serial.printf("[WAND] cap %s (%s), give %s (%s), stack %u/%u, strip %s\n", inputsCapOpen() ? "open" : "closed",
                  inputsCapSimulated() ? "sim" : "hall", inputsGiveHeld() ? "held" : "released",
                  inputsGiveSimulated() ? "sim" : "button", stack.count(), dl::LightStack::kCapacity,
                  stripBusy() ? "animating" : "idle");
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

// Settles a lit tip down the strip if there is room. Updates the stack first, then animates.
void settleTip(uint32_t now) {
    if (!stack.tipLit()) return;
    const dl::Rgb c = stack.tip();
    uint8_t slot;
    if (!stack.settle(slot)) {
        Serial.println("[WAND] Side slots full, tip stays");
        return;
    }
    pendingTake = false;  // a settle supersedes a pending debug take
    stripMoveDown(c, slot, now);
    saveStack();
    Serial.printf("[WAND] Settled tip to slot %u\n", slot);
}

void handleInput() {
    while (Serial.available()) {
        const int c = Serial.read();
        const uint32_t now = millis();
        if (c == '?') {
            Serial.println("[WAND] ? help, s status, o/c simulate cap open/closed, g toggle simulated give, "
                           "h hardware inputs, t start frame-count trial, x stop trial, r reset, + capture color, - raise and take tip");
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
            if (!trial) {
                trial = true;
                Serial.println("[TRIAL] started");
                if (!attemptOpen()) startAttempt(now);
            }
        } else if (c == 'x') {
            if (trial) {
                trial = false;
                attemptCancel();
                Serial.println("[TRIAL] stopped");
            }
        } else if (c == 'r') {
            stack.clear();
            pendingTake = false;
            storeClear(StackKey);
            stripCancel();
            stripShowStack(stack);
            Serial.println("[WAND] Stack reset");
        } else if (c == '+') {
            const dl::Rgb col = DebugPalette[debugIndex % (sizeof(DebugPalette) / sizeof(DebugPalette[0]))];
            if (stack.capture(col)) {
                ++debugIndex;
                stripTipFade(dl::Rgb{0, 0, 0}, col, 0, TipFadeMs, now);
                saveStack();
                Serial.printf("[WAND] Captured (%u,%u,%u)\n", col.r, col.g, col.b);
            } else {
                Serial.println("[WAND] Cannot capture, tip lit or stack full");
            }
        } else if (c == '-') {
            uint8_t slot;
            if (!stack.tipLit() && stack.raiseTop(slot)) {
                stripMoveUp(stack.tip(), slot, now);
                pendingTake = true;
                saveStack();
                Serial.printf("[WAND] Raising slot %u\n", slot);
            } else {
                Serial.println("[WAND] Cannot raise, tip lit or stack empty");
            }
        }
    }
}
}  // namespace

void setup() {
    Serial.begin(115200);
    delay(250);
    Serial.println("[WAND] Deluminator wand booting");
    inputsBegin();
    stripBegin();
    irTxBegin();
    if (!radioBegin()) Serial.println("[WAND] Warning: radio failed, running without it");
    dl::StackRecord rec;
    if (storeLoad(StackKey, rec) && stack.fromRecord(rec)) {
        Serial.printf("[WAND] Restored stack with %u lights\n", stack.count());
    } else {
        stack.clear();
        Serial.println("[WAND] Using empty stack");
    }
    stripShowStack(stack);
    settleTip(millis());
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
        settleTip(now);
    }
    const bool give = inputsGiveHeld();
    if (give != lastGive) {
        lastGive = give;
        Serial.println(give ? "[GIVE] held" : "[GIVE] released");
    }

    if (pendingTake && !stripBusy()) {
        pendingTake = false;
        dl::Rgb c;
        if (stack.takeTip(c)) {
            stripTipFade(c, dl::Rgb{0, 0, 0}, 0, TipFadeMs, now);
            saveStack();
            Serial.println("[WAND] Took tip");
        } else {
            Serial.println("[WAND] Take skipped, tip already dark");
        }
    }

    drainRadio();
    if (attemptPoll(now) && trial) logTrial();
    if (trial && !attemptOpen()) startAttempt(millis());

    stripSearchPulse(inputsCapOpen());
    stripUpdate(now, stack);
    delay(1);
}

#endif  // DELUMINATOR_WAND
