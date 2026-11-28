#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "color.h"
#include "protocol.h"

namespace dl {

struct LampState {
    bool lit;
    Rgb color;
};

// Collects IR frames of one session and reports once the burst has gone quiet, or as soon as
// every expected frame has arrived.
class HelloCollector {
public:
    HelloCollector(uint32_t quietMs, uint8_t expectedFrames) : quietMs_(quietMs), expected_(expectedFrames) {}

    void onFrame(uint16_t session, uint8_t level, uint32_t now) {
        if (session == reported_) return;
        if (!active_ || session != session_) {
            active_ = true;
            session_ = session;
            frames_ = 0;
            weakest_ = level;
        }
        if (frames_ < 255) ++frames_;
        if (level < weakest_) weakest_ = level;
        last_ = now;
    }

    bool poll(uint32_t now, uint16_t &session, uint8_t &framesHeard, uint8_t &weakestLevel) {
        if (!active_) return false;
        const bool complete = expected_ != 0 && frames_ >= expected_;
        if (!complete && static_cast<uint32_t>(now - last_) < quietMs_) return false;
        session = session_;
        framesHeard = frames_;
        weakestLevel = weakest_;
        reported_ = session_;
        active_ = false;
        return true;
    }

private:
    uint32_t quietMs_;
    uint8_t expected_;
    bool active_ = false;
    uint16_t session_ = 0;
    uint16_t reported_ = 0;
    uint8_t frames_ = 0;
    uint8_t weakest_ = 0;
    uint32_t last_ = 0;
};

constexpr uint8_t kLampRecordVersion = 1;

#pragma pack(push, 1)
struct LampRecord {
    uint8_t version;
    uint8_t lit;
    Rgb color;
    uint8_t hasTxn;
    uint16_t lastTxn;
    StartAckMsg lastAck;
};
#pragma pack(pop)
static_assert(sizeof(LampRecord) == 18, "LampRecord must be 18 bytes (1+1+3+1+2+10)");

struct StartOutcome {
    StartAckMsg ack;
    bool startFade;
    Action action;
    LampState from;
    LampState to;
};

class LampController {
public:
    LampController(uint8_t lampId, LampState defaults) : id_(lampId), defaults_(defaults), state_(defaults) {
        memset(&lastAck_, 0, sizeof(lastAck_));
    }

    const LampState &state() const { return state_; }

    StartOutcome handleStart(const StartMsg &m) {
        StartOutcome o;
        o.action = m.action;
        o.from = state_;
        o.to = state_;
        o.startFade = false;
        if (hasTxn_ && m.txn == lastTxn_) {
            o.ack = lastAck_;
            return o;
        }
        bool ok = false;
        LampState next = state_;
        switch (m.action) {
            case Action::Capture:
                if (state_.lit && m.expectLit == 1) {
                    next = LampState{false, Rgb{0, 0, 0}};
                    ok = true;
                }
                break;
            case Action::Release:
                if (!state_.lit && m.expectLit == 0 && !isOff(m.color)) {
                    next = LampState{true, m.color};
                    ok = true;
                }
                break;
            case Action::Merge:
                if (state_.lit && m.expectLit == 1) {
                    next = LampState{true, mixColors(state_.color, m.color)};
                    ok = true;
                }
                break;
            default:
                break;  // None and out-of-range values are rejected
        }
        if (ok) {
            state_ = next;
            o.to = next;
            o.startFade = true;
        }
        StartAckMsg ack = makeMsg<StartAckMsg>(id_);
        ack.txn = m.txn;
        ack.result = ok ? AckResult::Ok : AckResult::Rejected;
        ack.lit = state_.lit ? 1 : 0;
        ack.color = state_.color;
        hasTxn_ = true;
        lastTxn_ = m.txn;
        lastAck_ = ack;
        o.ack = ack;
        return o;
    }

    void reset() {
        state_ = defaults_;
        hasTxn_ = false;
        lastTxn_ = 0;
        memset(&lastAck_, 0, sizeof(lastAck_));
    }

    LampRecord toRecord() const {
        LampRecord r;
        memset(&r, 0, sizeof(r));
        r.version = kLampRecordVersion;
        r.lit = state_.lit ? 1 : 0;
        r.color = state_.color;
        r.hasTxn = hasTxn_ ? 1 : 0;
        r.lastTxn = lastTxn_;
        r.lastAck = lastAck_;
        return r;
    }

    bool fromRecord(const LampRecord &r) {
        if (r.version != kLampRecordVersion || r.lit > 1 || r.hasTxn > 1) return false;
        state_ = LampState{r.lit == 1, r.color};
        hasTxn_ = r.hasTxn == 1;
        lastTxn_ = r.lastTxn;
        lastAck_ = r.lastAck;
        return true;
    }

    HelloMsg makeHello(uint16_t session, uint8_t frames, uint8_t weakest) const {
        HelloMsg h = makeMsg<HelloMsg>(id_);
        h.session = session;
        h.framesHeard = frames;
        h.weakestLevel = weakest;
        h.lit = state_.lit ? 1 : 0;
        h.color = state_.color;
        return h;
    }

private:
    uint8_t id_;
    LampState defaults_;
    LampState state_;
    bool hasTxn_ = false;
    uint16_t lastTxn_ = 0;
    StartAckMsg lastAck_;
};

}  // namespace dl
