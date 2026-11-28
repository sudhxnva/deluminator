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
uint32_t lastSendMs = 0;

void sendFrame() {
    const uint32_t frame = dl::encodeIrFrame(session, DiscoveryLevel);
    IrSender.sendPulseDistanceWidth(CarrierKHz, NEC_HEADER_MARK, NEC_HEADER_SPACE, NEC_BIT_MARK, NEC_ONE_SPACE,
                                    NEC_BIT_MARK, NEC_ZERO_SPACE, frame, NEC_BITS, PROTOCOL_IS_LSB_FIRST, 0, 0);
}
}  // namespace

void irTxBegin() { IrSender.begin(IrTxPin); }

void attemptStart(uint32_t now) {
    uint16_t s = static_cast<uint16_t>(esp_random() & 0x0FFF);
    if (s == 0) s = 1;
    session = s;
    sent = 0;
    windowOpen = true;
    sendFrame();
    sent = 1;
    lastSendMs = millis();
    (void)now;
}

bool attemptPoll(uint32_t now) {
    if (!windowOpen) return false;
    if (sent < FrameCount) {
        if (now - lastSendMs >= FrameIntervalMs) {
            sendFrame();
            ++sent;
            lastSendMs = millis();
        }
        return false;
    }
    if (now - lastSendMs >= ReplyWindowMs) {
        windowOpen = false;
        return true;
    }
    return false;
}

void attemptCancel() { windowOpen = false; }
bool attemptOpen() { return windowOpen; }
uint16_t attemptSession() { return session; }

#endif  // DELUMINATOR_WAND
