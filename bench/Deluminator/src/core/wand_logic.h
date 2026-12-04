#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "protocol.h"

namespace dl {

enum class Pick : uint8_t { None, Selected, Ambiguous };

struct PickResult {
    Pick kind;
    HelloMsg hello;
    uint8_t mac[6];
};

// Collects HELLO replies for one IR session and picks the lamp the wand pointed at.
class Selector {
public:
    static constexpr uint8_t kMaxReplies = 8;

    explicit Selector(uint8_t frameMargin) : margin_(frameMargin) {}

    void begin(uint16_t session) {
        session_ = session;
        count_ = 0;
        duplicate_ = 0;
    }

    // Replies are de-duplicated by MAC. The same lamp ID from a second MAC (two boards flashed
    // with one ID) is kept but makes the attempt Ambiguous; duplicateLamp() names that ID.
    bool add(const HelloMsg &m, const uint8_t mac[6]) {
        if (m.session != session_ || m.h.lamp == 0 || count_ >= kMaxReplies) return false;
        for (uint8_t i = 0; i < count_; i++) {
            if (memcmp(macs_[i], mac, 6) == 0) return false;
        }
        for (uint8_t i = 0; i < count_; i++) {
            if (replies_[i].h.lamp == m.h.lamp && duplicate_ == 0) duplicate_ = m.h.lamp;
        }
        replies_[count_] = m;
        memcpy(macs_[count_], mac, 6);
        count_++;
        return true;
    }

    PickResult result() const {
        PickResult r;
        memset(&r, 0, sizeof(r));
        if (count_ == 0) {
            r.kind = Pick::None;
            return r;
        }
        uint8_t best = 0;
        for (uint8_t i = 1; i < count_; i++) {
            if (better(replies_[i], replies_[best])) best = i;
        }
        r.hello = replies_[best];
        memcpy(r.mac, macs_[best], 6);
        r.kind = Pick::Selected;
        bool haveRunner = false;
        uint8_t runner = 0;
        for (uint8_t i = 0; i < count_; i++) {
            if (i == best) continue;
            if (!haveRunner || better(replies_[i], replies_[runner])) {
                runner = i;
                haveRunner = true;
            }
        }
        if (duplicate_ != 0) {
            r.kind = Pick::Ambiguous;
        } else if (haveRunner) {
            const HelloMsg &b = replies_[best];
            const HelloMsg &o = replies_[runner];
            bool clear = b.weakestLevel < o.weakestLevel ||
                         (b.weakestLevel == o.weakestLevel &&
                          (uint16_t)b.framesHeard >= (uint16_t)o.framesHeard + margin_);
            if (!clear) r.kind = Pick::Ambiguous;
        }
        return r;
    }

    uint8_t duplicateLamp() const { return duplicate_; }
    uint8_t replyCount() const { return count_; }
    const HelloMsg &reply(uint8_t i) const { return replies_[i]; }

private:
    // Lower weakestLevel is better; ties go to more frames heard.
    static bool better(const HelloMsg &a, const HelloMsg &b) {
        if (a.weakestLevel != b.weakestLevel) return a.weakestLevel < b.weakestLevel;
        return a.framesHeard > b.framesHeard;
    }

    uint8_t margin_;
    uint16_t session_ = 0;
    uint8_t count_ = 0;
    uint8_t duplicate_ = 0;
    HelloMsg replies_[kMaxReplies];
    uint8_t macs_[kMaxReplies][6];
};

// Resends a START until it is acknowledged or maxTries sends have gone unanswered.
class StartRetry {
public:
    enum class Step : uint8_t { Idle, Wait, Resend, GaveUp };

    StartRetry(uint32_t ackTimeoutMs, uint8_t maxTries)
        : timeout_(ackTimeoutMs), maxTries_(maxTries) {}

    // The first send counts as try 1.
    void begin(uint16_t txn, uint32_t now) {
        txn_ = txn;
        lastSend_ = now;
        tries_ = 1;
        active_ = true;
    }

    bool onAck(uint16_t txn) {
        if (!active_ || txn != txn_) return false;
        active_ = false;
        return true;
    }

    Step poll(uint32_t now) {
        if (!active_) return Step::Idle;
        if (now - lastSend_ < timeout_) return Step::Wait;
        if (tries_ >= maxTries_) {
            active_ = false;
            return Step::GaveUp;
        }
        tries_++;
        lastSend_ = now;
        return Step::Resend;
    }

private:
    uint32_t timeout_;
    uint8_t maxTries_;
    uint16_t txn_ = 0;
    uint32_t lastSend_ = 0;
    uint8_t tries_ = 0;
    bool active_ = false;
};

// A START that ran out of retries without an ACK. The lamp may still have applied it (the ACK was
// lost or arrived late), so the wand keeps it: a late ACK for this txn is still honored, the same
// START is resent over the radio on an interval (no aiming needed), and the next time this lamp
// is selected it is resent too. Lamps answer a repeated txn with the
// cached ACK, so the resend reports what actually happened instead of re-deciding from a HELLO
// that already reflects the wand's own change.
class PendingStart {
public:
    void remember(const uint8_t mac[6], const StartMsg &msg, const HelloMsg &target, uint32_t now) {
        memcpy(mac_, mac, 6);
        msg_ = msg;
        target_ = target;
        since_ = lastSend_ = now;
        active_ = true;
    }

    // True once every intervalMs; a true result restarts the interval.
    bool dueResend(uint32_t now, uint32_t intervalMs) {
        if (!active_ || static_cast<uint32_t>(now - lastSend_) < intervalMs) return false;
        lastSend_ = now;
        return true;
    }

    bool expired(uint32_t now, uint32_t limitMs) const {
        return active_ && static_cast<uint32_t>(now - since_) >= limitMs;
    }

    void clear() { active_ = false; }
    bool active() const { return active_; }
    bool isLamp(const uint8_t mac[6]) const { return active_ && memcmp(mac_, mac, 6) == 0; }
    bool matchesAck(const uint8_t mac[6], uint16_t txn) const { return isLamp(mac) && msg_.txn == txn; }

    const uint8_t *mac() const { return mac_; }
    const StartMsg &msg() const { return msg_; }
    const HelloMsg &target() const { return target_; }

private:
    bool active_ = false;
    uint8_t mac_[6] = {};
    StartMsg msg_{};
    HelloMsg target_{};
    uint32_t since_ = 0;
    uint32_t lastSend_ = 0;
};

// Per-cue rate limit. Cue ids >= kMaxCues are never limited.
class CueLimiter {
public:
    static constexpr uint8_t kMaxCues = 32;

    explicit CueLimiter(uint32_t repeatMs) : repeat_(repeatMs) { reset(); }

    bool allow(uint8_t cueId, uint32_t now) {
        if (cueId >= kMaxCues) return true;
        if (played_[cueId] && now - last_[cueId] < repeat_) return false;
        played_[cueId] = true;
        last_[cueId] = now;
        return true;
    }

    void reset() {
        for (uint8_t i = 0; i < kMaxCues; i++) {
            played_[i] = false;
            last_[i] = 0;
        }
    }

private:
    uint32_t repeat_;
    bool played_[kMaxCues];
    uint32_t last_[kMaxCues];
};

}  // namespace dl
