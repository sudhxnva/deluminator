#include "../../Config.h"

#ifdef DELUMINATOR_LAMP

#define NO_LED_FEEDBACK_CODE
#define DECODE_ONKYO
// IRremote is header-only with definitions: include it in this translation unit only.
#include <IRremote.hpp>

#include "../core/protocol.h"
#include "ir_rx.h"

namespace {
bool diagnostics = false;
}

void irRxBegin() {
    IrReceiver.begin(IrRxPin, DISABLE_LED_FEEDBACK);
    pinMode(IrRxPin, INPUT_PULLUP);
}

bool irRxToggleDiagnostics() {
    diagnostics = !diagnostics;
    return diagnostics;
}

bool irRxPoll(uint16_t &session, uint8_t &level) {
    if (!IrReceiver.decode()) {
        return false;
    }
    const auto &frame = IrReceiver.decodedIRData;
    const bool necTiming = frame.protocol == ONKYO || frame.protocol == NEC2;
    const bool completeFrame = necTiming && frame.numberOfBits == NEC_BITS && frame.rawlen == 2 * NEC_BITS + 4;
    bool valid = false;
    if (completeFrame && matchMark(IrReceiver.irparams.rawbuf[frame.rawlen - 1], NEC_BIT_MARK) &&
        IrReceiver.decodeStrictPulseDistanceWidthData(NEC_BITS, 3, NEC_BIT_MARK, NEC_ONE_SPACE, NEC_BIT_MARK,
                                                      NEC_ZERO_SPACE, false)) {
        valid = dl::decodeIrFrame(frame.decodedRawData, session, level);
    }
    if (diagnostics) {
        Serial.printf("[IR] Frame: %u pulses, %u bits, raw 0x%08lX, %s\n", frame.rawlen, frame.numberOfBits,
                      static_cast<unsigned long>(frame.decodedRawData), valid ? "valid" : "rejected");
        // TEMP DEBUG: raw ticks (50 us) of rejected complete frames
        if (!valid && frame.numberOfBits == NEC_BITS) {
            Serial.print("[IR] ticks");
            for (IRRawlenType i = 1; i < frame.rawlen; i++) Serial.printf(" %u", IrReceiver.irparams.rawbuf[i]);
            Serial.println();
        }
    }
    IrReceiver.resume();
    return valid;
}

#endif  // DELUMINATOR_LAMP
