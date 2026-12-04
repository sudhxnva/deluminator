#include "../../Config.h"

#ifdef DELUMINATOR_LAMP

#include "../core/lamp_logic.h"
#include "../core/protocol.h"
#include "../radio.h"
#include "../store.h"
#include "ir_rx.h"
#include "ring.h"

namespace {
constexpr const char *LampKey = "lamp";

dl::LampController lamp(DELUMINATOR_LAMP_ID, dl::LampState{true, DefaultColors[DELUMINATOR_LAMP_ID]});
dl::HelloCollector collector(HelloQuietMs, FrameCount);
bool radioReady = false;

dl::Rgb outputColor(const dl::LampState &s) { return s.lit ? s.color : dl::Rgb{0, 0, 0}; }

const char *colorName(dl::Rgb c) {
    if (c == DefaultColors[1]) return "red";
    if (c == DefaultColors[2]) return "green";
    if (c == DefaultColors[3]) return "blue";
    if (c == DefaultColors[4]) return "amber";
    return "custom";
}

void describe(const dl::LampState &s, char *buf, size_t n) {
    if (!s.lit) {
        snprintf(buf, n, "dark");
    } else {
        snprintf(buf, n, "lit %s (%u,%u,%u)", colorName(s.color), s.color.r, s.color.g, s.color.b);
    }
}

void printStatus() {
    char buf[48];
    describe(lamp.state(), buf, sizeof(buf));
    Serial.printf("[LAMP %02d] %s, radio %s, ring %s\n", DELUMINATOR_LAMP_ID, buf, radioReady ? "ready" : "down",
                  ringBusy() ? "fading" : "idle");
}

void handleInput() {
    while (Serial.available()) {
        const int c = Serial.read();
        if (c == '?') {
            Serial.printf("[LAMP %02d] ? help, s status, r reset, d toggle IR diagnostics. IR GPIO%u, ring GPIO%u.\n",
                          DELUMINATOR_LAMP_ID, IrRxPin, RingPin);
        } else if (c == 's') {
            printStatus();
        } else if (c == 'r') {
            lamp.reset();
            storeClear(LampKey);
            ringShow(outputColor(lamp.state()));
            Serial.printf("[LAMP %02d] Reset to defaults\n", DELUMINATOR_LAMP_ID);
            printStatus();
        } else if (c == 'd') {
            Serial.printf("[LAMP %02d] IR diagnostics %s\n", DELUMINATOR_LAMP_ID, irRxToggleDiagnostics() ? "on" : "off");
        }
    }
}

void handleStart(const dl::StartMsg &m) {
    Serial.printf("[LAMP %02d] START txn %u action %u expectLit %u color (%u,%u,%u)\n", DELUMINATOR_LAMP_ID, m.txn,
                  static_cast<unsigned>(m.action), m.expectLit, m.color.r, m.color.g, m.color.b);
    const dl::StartOutcome o = lamp.handleStart(m);
    if (o.startFade) {
        // Persist before acking so a power loss never leaves the wand ahead of the lamp.
        const dl::LampRecord rec = lamp.toRecord();
        const uint32_t t0 = millis();
        if (!storeSave(LampKey, rec)) {
            Serial.printf("[LAMP %02d] Warning: could not save state\n", DELUMINATOR_LAMP_ID);
        }
        // The ACK waits on this save; the wand gives up after MaxStartTries x AckTimeoutMs.
        const uint32_t took = millis() - t0;
        if (took > 50) Serial.printf("[DIAG] lamp save took %lu ms before ACK\n", static_cast<unsigned long>(took));
    }
    const bool sent = radioSend(ControllerMac, &o.ack, sizeof(o.ack));
    Serial.printf("[LAMP %02d] ACK txn %u %s lit %u%s%s\n", DELUMINATOR_LAMP_ID, o.ack.txn,
                  o.ack.result == dl::AckResult::Ok ? "ok" : "rejected", o.ack.lit,
                  o.startFade ? "" : " (no state change)", sent ? "" : " SEND FAILED");
    if (!o.startFade) return;
    const uint32_t now = millis();
    if (o.action == dl::Action::Capture) {
        ringFade(outputColor(o.from), outputColor(o.to), 0, LampFadeMs, now);
    } else {
        ringFade(outputColor(o.from), outputColor(o.to), GiveDelayMs, LampFadeMs, now);
    }
    char buf[48];
    describe(lamp.state(), buf, sizeof(buf));
    Serial.printf("[LAMP %02d] State now %s\n", DELUMINATOR_LAMP_ID, buf);
}

void handleRadio() {
    RadioPacket p;
    while (radioReceive(p)) {
        if (memcmp(p.mac, ControllerMac, sizeof(ControllerMac)) != 0) continue;
        dl::MsgType type;
        if (!dl::peekType(p.data, p.len, type)) continue;
        if (type == dl::MsgType::Start) {
            dl::StartMsg m;
            if (dl::parseMsg(p.data, p.len, m)) handleStart(m);
        } else if (type == dl::MsgType::Reset) {
            dl::ResetMsg m;
            if (!dl::parseMsg(p.data, p.len, m)) continue;
            lamp.reset();
            storeClear(LampKey);
            ringShow(outputColor(lamp.state()));
            Serial.printf("[LAMP %02d] RESET from wand, back to defaults\n", DELUMINATOR_LAMP_ID);
        }
    }
}

void handleIr() {
    uint16_t session;
    uint8_t level;
    const uint32_t now = millis();
    while (irRxPoll(session, level)) {
        collector.onFrame(session, level, now);
    }
    uint8_t frames, weakest;
    if (collector.poll(now, session, frames, weakest)) {
        const dl::HelloMsg hello = lamp.makeHello(session, frames, weakest);
        const bool sent = radioReady && radioSend(ControllerMac, &hello, sizeof(hello));
        Serial.printf("[LAMP %02d] HELLO session %u frames %u weakest %u lit %u %s\n", DELUMINATOR_LAMP_ID, session,
                      frames, weakest, hello.lit, sent ? "sent" : "failed");
    }
}
}  // namespace

void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    // Never block on USB serial. When the board is plugged into a computer that is not
    // reading the port, each print otherwise waits up to 2 s (20 x 100 ms in HWCDC), which
    // froze the wand for ~15 s between a lamp's ACK and the choreography. Unread log lines
    // are dropped instead.
    Serial.setTxTimeoutMs(0);
#endif
    delay(250);
    Serial.printf("[LAMP %02d] Deluminator lamp booting\n", DELUMINATOR_LAMP_ID);
    ringBegin();
    dl::LampRecord rec;
    if (storeLoad(LampKey, rec) && lamp.fromRecord(rec)) {
        Serial.printf("[LAMP %02d] Restored saved state\n", DELUMINATOR_LAMP_ID);
    } else {
        lamp.reset();
        Serial.printf("[LAMP %02d] Using default state\n", DELUMINATOR_LAMP_ID);
    }
    ringShow(outputColor(lamp.state()));
    radioReady = radioBegin() && radioEnsurePeer(ControllerMac);
    irRxBegin();
    printStatus();
    Serial.printf("[LAMP %02d] Send ? for commands.\n", DELUMINATOR_LAMP_ID);
}

void loop() {
    handleInput();
    handleRadio();
    handleIr();
    ringUpdate(millis());
    delay(1);
}

#endif  // DELUMINATOR_LAMP
