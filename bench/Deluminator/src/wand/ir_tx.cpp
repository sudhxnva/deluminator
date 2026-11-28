#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#define DISABLE_CODE_FOR_RECEIVER
#define NO_LED_FEEDBACK_CODE
// IRremote is header-only with definitions: include it in this translation unit only.
#include <IRremote.hpp>

#include "../core/protocol.h"
#include "ir_tx.h"

namespace {
constexpr uint8_t DiscoveryLevel = 0;

bool windowOpen = false;
uint16_t session = 0;
uint8_t sent = 0;
uint32_t lastStartMs = 0;
uint32_t lastEndMs = 0;

void sendFrame() {
    const uint32_t frame = dl::encodeIrFrame(session, DiscoveryLevel);
    IrSender.sendPulseDistanceWidth(CarrierKHz, NEC_HEADER_MARK, NEC_HEADER_SPACE, NEC_BIT_MARK, NEC_ONE_SPACE,
                                    NEC_BIT_MARK, NEC_ZERO_SPACE, frame, NEC_BITS, PROTOCOL_IS_LSB_FIRST, 0, 0);
}
}  // namespace

void irTxBegin() {
    IrSender.begin(IrTxPin);
    // Seed once; later attempts count up so a session never repeats back to back.
    session = static_cast<uint16_t>(esp_random() & 0x0FFF);
    if (session == 0) session = 1;
}

// Frame spacing is start-to-start (FrameIntervalMs); the reply window runs from the end of the last send.
static void sendTimed() {
    lastStartMs = millis();
    sendFrame();
    lastEndMs = millis();
    ++sent;
}

void attemptStart(uint32_t) {
    session = dl::nextSession(session);
    sent = 0;
    windowOpen = true;
    sendTimed();
}

bool attemptPoll(uint32_t now) {
    if (!windowOpen) return false;
    if (sent < FrameCount) {
        if (now - lastStartMs >= FrameIntervalMs) sendTimed();
        return false;
    }
    if (now - lastEndMs >= ReplyWindowMs) {
        windowOpen = false;
        return true;
    }
    return false;
}

void attemptCancel() { windowOpen = false; }
bool attemptOpen() { return windowOpen; }
uint16_t attemptSession() { return session; }

#endif  // DELUMINATOR_WAND
