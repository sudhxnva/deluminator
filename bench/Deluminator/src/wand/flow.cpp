#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include <string.h>

#include "../core/decision.h"
#include "../core/protocol.h"
#include "../core/wand_logic.h"
#include "../radio.h"
#include "../store.h"
#include "cues.h"
#include "flow.h"
#include "ir_tx.h"
#include "strip.h"

namespace {
// Preparing covers both moves that must finish before a START: raise the top side color to the
// tip before a give, or settle a lit tip down before a capture.
enum class WandState : uint8_t { Closed, Searching, Preparing, AwaitAck, Choreo, Done };

constexpr const char *StackKey = "stack";
constexpr dl::Rgb Off{0, 0, 0};

dl::LightStack stack;
dl::Selector selector(FrameMargin);
dl::StartRetry retry(AckTimeoutMs, MaxStartTries);
dl::CueLimiter limiter(CueRepeatMs);
// A START that gave up without an ACK; see dl::PendingStart. resendPending marks a Preparing move
// that ends by resending it rather than sending a fresh START.
dl::PendingStart pending;
bool resendPending = false;

WandState state = WandState::Closed;
bool giveHeld = false;      // latched when the cap opened
bool closePending = false;  // cap closed during AwaitAck/Choreo
bool reopenPending = false; // and opened again before the transfer finished
bool reopenGive = false;
bool trial = false;
uint16_t txn = 0;
// After a no-op cue the next attempt waits so its blocking IR sends do not stall the cue's
// haptics or input polling. Only meaningful while Searching.
bool attemptDeferred = false;
uint32_t nextAttemptAt = 0;
// Choreo lasts until the strip is idle and this time has passed, so a give is not over on the
// wand while the lamp is still fading in (GiveDelayMs + LampFadeMs after the ACK).
uint32_t choreoUntil = 0;

// The transaction in flight. Kept from selection until the transfer ends.
dl::Action action = dl::Action::None;
dl::HelloMsg target;
uint8_t targetMac[6] = {};
dl::StartMsg startMsg;

const char *stateName(WandState s) {
    switch (s) {
    case WandState::Closed: return "Closed";
    case WandState::Searching: return "Searching";
    case WandState::Preparing: return "Preparing";
    case WandState::AwaitAck: return "AwaitAck";
    case WandState::Choreo: return "Choreo";
    case WandState::Done: return "Done";
    }
    return "?";
}

const char *actionName(dl::Action a) {
    switch (a) {
    case dl::Action::Capture: return "Capture";
    case dl::Action::Release: return "Release";
    case dl::Action::Merge: return "Merge";
    default: return "None";
    }
}

void setState(WandState s, const char *reason) {
    Serial.printf("[STATE %lu] %s -> %s (%s)\n", static_cast<unsigned long>(millis()), stateName(state), stateName(s), reason);
    state = s;
}

void saveStack() {
    const dl::StackRecord rec = stack.toRecord();
    const uint32_t t0 = millis();
    if (!storeSave(StackKey, rec)) Serial.println("[WAND] Warning: could not save stack");
    const uint32_t took = millis() - t0;
    if (took > 20) Serial.printf("[DIAG] stack save took %lu ms\n", static_cast<unsigned long>(took));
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
    stripMoveDown(c, slot, now);
    saveStack();
    Serial.printf("[WAND] Settled tip to slot %u\n", slot);
}

// Returns true if the cue actually played.
bool cueLimited(Cue c, uint32_t now) {
    if (!limiter.allow(static_cast<uint8_t>(c), now)) return false;
    playCue(c);
    return true;
}

void warnDuplicateId() {
    if (selector.duplicateLamp() != 0) {
        Serial.printf("[PICK] Duplicate lamp ID %02u from two MACs\n", selector.duplicateLamp());
    }
}

void startAttempt(uint32_t now) {
    attemptDeferred = false;
    attemptStart(now);
    selector.begin(attemptSession());
}

// Starts the next attempt now, or after CueCooldownMs when a cue just played.
void nextAttempt(bool cuePlayed, uint32_t now) {
    if (!cuePlayed) {
        startAttempt(now);
        return;
    }
    attemptDeferred = true;
    nextAttemptAt = now + CueCooldownMs;
}

void beginOpening(bool give, const char *reason, uint32_t now) {
    giveHeld = give;
    resendPending = false;
    limiter.reset();
    closePending = reopenPending = false;
    attemptDeferred = false;
    action = dl::Action::None;
    setState(WandState::Searching, reason);
    Serial.printf("[WAND] Give %s for this opening\n", giveHeld ? "held" : "not held");
    startAttempt(now);
}

void enterClosed(const char *reason, uint32_t now) {
    setState(WandState::Closed, reason);
    action = dl::Action::None;
    attemptDeferred = false;
    resendPending = false;
    settleTip(now);
}

// Ends AwaitAck or Choreo: a close that arrived meanwhile wins, then a reopen starts a new opening.
// cuePlayed delays the next attempt by CueCooldownMs when returning to Searching.
void endTransfer(WandState next, const char *reason, uint32_t now, bool cuePlayed = false) {
    if (closePending) {
        closePending = false;
        enterClosed(reason, now);
        if (reopenPending) {
            reopenPending = false;
            beginOpening(reopenGive, "cap reopened during transfer", now);
        }
        return;
    }
    if (next == WandState::Searching) {
        action = dl::Action::None;
        setState(WandState::Searching, reason);
        nextAttempt(cuePlayed, now);
    } else {
        setState(next, reason);
    }
}

void transmitStart(const char *reason, uint32_t now) {
    Serial.printf("[TXN] START txn %u %s to L%02u expectLit %u color (%u,%u,%u)\n", startMsg.txn,
                  actionName(startMsg.action), target.h.lamp, startMsg.expectLit, startMsg.color.r, startMsg.color.g,
                  startMsg.color.b);
    if (!radioSend(targetMac, &startMsg, sizeof(startMsg))) Serial.println("[TXN] Send failed, will retry");
    retry.begin(startMsg.txn, now);
    setState(WandState::AwaitAck, reason);
}

void sendStart(const char *reason, uint32_t now) {
    if (pending.active()) {
        // A different lamp's transfer is starting, so the unconfirmed one can no longer be replayed
        // safely against the stack.
        Serial.printf("[TXN] Dropping unconfirmed txn %u for L%02u\n", pending.msg().txn, pending.target().h.lamp);
        pending.clear();
    }
    if (++txn == 0) txn = 1;
    startMsg = dl::makeMsg<dl::StartMsg>(dl::kWandId);
    startMsg.txn = txn;
    startMsg.action = action;
    startMsg.expectLit = target.lit;
    startMsg.color = action == dl::Action::Capture ? Off : stack.tip();
    transmitStart(reason, now);
}

// Makes the unconfirmed START the transaction in flight again.
void adoptPending() {
    target = pending.target();
    memcpy(targetMac, pending.mac(), sizeof(targetMac));
    startMsg = pending.msg();
    action = startMsg.action;
}

// Sends the unconfirmed START again with its original txn. The lamp either applies it now or, if it
// already did, repeats its cached ACK.
void resendPendingStart(const char *reason, uint32_t now) {
    resendPending = false;
    adoptPending();
    Serial.printf("[TXN] Resending unconfirmed txn %u\n", startMsg.txn);
    transmitStart(reason, now);
}

// The pending START's lamp was selected again. Returns false if it cannot be replayed, in which
// case the pending record is dropped and the caller decides afresh.
bool resumePending(uint32_t now) {
    const dl::StartMsg &m = pending.msg();
    const bool give = m.action != dl::Action::Capture;
    uint8_t slot;
    if (give && !stack.tipLit()) {
        // The cap closed meanwhile and the tip settled; raise the same color back up first.
        if (stack.count() > 0 && stack.side(stack.count() - 1) == m.color && stack.raiseTop(slot)) {
            stripMoveUp(stack.tip(), slot, now);
            saveStack();
            adoptPending();
            resendPending = true;
            setState(WandState::Preparing, "raise tip to resend give");
            return true;
        }
    } else if (give && !(stack.tip() == m.color)) {
        // Tip holds a different color; fall through and drop.
    } else if (!give && stack.tipLit()) {
        if (stack.settle(slot)) {
            stripMoveDown(stack.side(slot), slot, now);
            saveStack();
            adoptPending();
            resendPending = true;
            setState(WandState::Preparing, "settle tip to resend capture");
            return true;
        }
    } else {
        resendPendingStart("resend unconfirmed", now);
        return true;
    }
    Serial.printf("[TXN] Cannot replay unconfirmed txn %u, dropping it\n", m.txn);
    pending.clear();
    return false;
}

// Called when a discovery attempt's reply window closes while Searching.
void evaluateAttempt(uint32_t now) {
    bool cuePlayed = false;
    const dl::PickResult r = selector.result();
    warnDuplicateId();
    if (r.kind == dl::Pick::Ambiguous) {
        Serial.printf("[SEARCH] Ambiguous, %u replies\n", selector.replyCount());
        cuePlayed = cueLimited(Cue::Ambiguous, now);
    } else if (r.kind == dl::Pick::Selected && pending.isLamp(r.mac) && resumePending(now)) {
        return;
    } else if (r.kind == dl::Pick::Selected && pending.active() && !pending.isLamp(r.mac)) {
        // Starting another transfer now could leave the stack out of step with the unconfirmed one.
        Serial.printf("[SEARCH] L%02u selected but txn %u for L%02u is unconfirmed, waiting\n", r.hello.h.lamp,
                      pending.msg().txn, pending.target().h.lamp);
    } else if (r.kind == dl::Pick::Selected) {
        target = r.hello;
        memcpy(targetMac, r.mac, sizeof(targetMac));
        const dl::Outcome o = dl::decide(target.lit != 0, stack, giveHeld);
        Serial.printf("[SEARCH] Selected L%02u (%s, f=%u) stack %u/%u give %s\n", target.h.lamp,
                      target.lit ? "lit" : "dark", target.framesHeard, stack.count(), dl::LightStack::kCapacity,
                      giveHeld ? "held" : "not held");
        uint8_t slot;
        switch (o) {
        case dl::Outcome::EmptyCue:
            Serial.println("[SEARCH] Nothing to do, wand empty");
            cuePlayed = cueLimited(Cue::Empty, now);
            break;
        case dl::Outcome::Capture:
            action = dl::Action::Capture;
            if (!stack.tipLit()) {
                sendStart("capture", now);
                return;
            }
            // Tip still lit from a give that did not complete: settle it first.
            if (stack.settle(slot)) {
                stripMoveDown(stack.side(slot), slot, now);
                saveStack();
                setState(WandState::Preparing, "settle tip before capture");
                return;
            }
            Serial.println("[SEARCH] Cannot settle tip before capture");
            action = dl::Action::None;
            break;
        case dl::Outcome::Release:
        case dl::Outcome::Merge:
            action = o == dl::Outcome::Release ? dl::Action::Release : dl::Action::Merge;
            if (stack.tipLit()) {
                sendStart(actionName(action), now);
                return;
            }
            if (stack.raiseTop(slot)) {
                stripMoveUp(stack.tip(), slot, now);
                saveStack();
                setState(WandState::Preparing, "raise top before give");
                return;
            }
            Serial.println("[SEARCH] Cannot raise a color before give");
            action = dl::Action::None;
            break;
        }
    }
    nextAttempt(cuePlayed, now);
}

// The lamp answered an unconfirmed START after the cap closed. Bring the stack in line with what
// the lamp did, without the open-cap choreography.
void applyClosedAck(const dl::StartAckMsg &ack, uint32_t now) {
    const dl::StartMsg m = pending.msg();
    const dl::Rgb captured = pending.target().color;
    pending.clear();
    Serial.printf("[TXN %lu] Late ACK txn %u from L%02u while closed, %s\n", static_cast<unsigned long>(now), ack.txn,
                  ack.h.lamp, ack.result == dl::AckResult::Ok ? "ok" : "rejected");
    if (ack.result != dl::AckResult::Ok) return;
    if (m.action == dl::Action::Capture) {
        if (!stack.capture(captured)) {
            Serial.println("[WAND] Warning: late capture did not fit the stack");
            return;
        }
        saveStack();
        playCue(Cue::CaptureWhoosh);
        settleTip(now);
        return;
    }
    // A give: the color left the wand. The close settled it to the top side unless the sides were full.
    uint8_t slot;
    const uint8_t sides = stack.sideCount();
    if (!stack.tipLit() && sides > 0 && stack.side(sides - 1) == m.color) stack.raiseTop(slot);
    dl::Rgb c;
    if (!stack.tipLit() || !(stack.tip() == m.color) || !stack.takeTip(c)) {
        Serial.println("[WAND] Warning: late give color not found in the stack");
        return;
    }
    saveStack();
    stripCancel();
    stripShowStack(stack);
    playCue(Cue::ReleaseWhoosh);
}

// Resends the unconfirmed START until the lamp answers or PendingLimitMs passes.
void chasePending(uint32_t now) {
    if (!pending.active() || (state != WandState::Searching && state != WandState::Closed)) return;
    if (pending.expired(now, PendingLimitMs)) {
        Serial.printf("[TXN] Gave up on unconfirmed txn %u for L%02u; stack may not match the lamp\n",
                      pending.msg().txn, pending.target().h.lamp);
        pending.clear();
        return;
    }
    if (pending.dueResend(now, PendingResendMs)) {
        Serial.printf("[TXN %lu] Chasing unconfirmed txn %u\n", static_cast<unsigned long>(now), pending.msg().txn);
        radioSend(pending.mac(), &pending.msg(), sizeof(dl::StartMsg));
    }
}

void onStartAck(const dl::StartAckMsg &ack, const uint8_t mac[6], uint32_t now) {
    if (state == WandState::Closed && pending.matchesAck(mac, ack.txn)) {
        applyClosedAck(ack, now);
        return;
    }
    if (state == WandState::Searching && pending.matchesAck(mac, ack.txn)) {
        // A late ACK for a START that already gave up. Pick the transfer back up where it left off.
        Serial.printf("[TXN %lu] Late ACK txn %u from L%02u\n", static_cast<unsigned long>(now), ack.txn, ack.h.lamp);
        attemptCancel();
        attemptDeferred = false;
        adoptPending();
        uint8_t slot;
        const uint8_t sides = stack.sideCount();
        if (action != dl::Action::Capture && !stack.tipLit() && sides > 0 && stack.side(sides - 1) == startMsg.color) {
            // The cap closed and reopened since, so the given color settled; lift it back to the tip.
            stack.raiseTop(slot);
            stripCancel();
            stripShowStack(stack);
        }
        retry.begin(startMsg.txn, now);
        setState(WandState::AwaitAck, "late ack");
    }
    if (state != WandState::AwaitAck || memcmp(mac, targetMac, sizeof(targetMac)) != 0 || ack.txn != startMsg.txn ||
        !retry.onAck(ack.txn)) {
        Serial.printf("[TXN] Ignored ACK txn %u from L%02u\n", ack.txn, ack.h.lamp);
        return;
    }
    if (pending.matchesAck(mac, ack.txn)) pending.clear();
    if (ack.result != dl::AckResult::Ok) {
        Serial.printf("[TXN] L%02u rejected txn %u\n", ack.h.lamp, ack.txn);
        endTransfer(WandState::Searching, "rejected", now);
        return;
    }
    Serial.printf("[TXN %lu] L%02u OK txn %u, lamp now %s (%u,%u,%u)\n", static_cast<unsigned long>(millis()), ack.h.lamp, ack.txn, ack.lit ? "lit" : "dark",
                  ack.color.r, ack.color.g, ack.color.b);
    dl::Rgb c = target.color;
    if (action == dl::Action::Capture) {
        if (!stack.capture(c)) Serial.println("[WAND] Warning: capture did not fit the stack");
        saveStack();
        stripTipFade(Off, c, LampFadeMs + FlightGapMs, TipFadeMs, now);
        playCue(Cue::CaptureWhoosh);
    } else {
        if (!stack.takeTip(c)) Serial.println("[WAND] Warning: tip was already dark");
        saveStack();
        stripTipFade(c, Off, 0, TipFadeMs, now);
        playCue(Cue::ReleaseWhoosh);
    }
    choreoUntil = now + (action == dl::Action::Capture ? 0 : GiveDelayMs + LampFadeMs);
    setState(WandState::Choreo, "ack ok");
}

void drainRadio(uint32_t now) {
    RadioPacket p;
    while (radioReceive(p)) {
        dl::MsgType type;
        if (!dl::peekType(p.data, p.len, type)) continue;
        if (type == dl::MsgType::Hello) {
            dl::HelloMsg hello;
            if (attemptOpen() && dl::parseMsg(p.data, p.len, hello) && selector.add(hello, p.mac)) {
                radioEnsurePeer(p.mac);
            }
        } else if (type == dl::MsgType::StartAck) {
            dl::StartAckMsg ack;
            if (dl::parseMsg(p.data, p.len, ack)) onStartAck(ack, p.mac, now);
        }
    }
}

void onCap(CapEvent ev, uint32_t now) {
    if (ev == CapEvent::Opened) {
        if (trial) {
            trial = false;
            attemptCancel();
            Serial.println("[TRIAL] stopped (cap opened)");
        }
        if (state == WandState::Closed) {
            beginOpening(inputsGiveHeld(), "cap opened", now);
        } else if (closePending) {
            reopenPending = true;
            reopenGive = inputsGiveHeld();
            Serial.println("[CAP] Reopened during transfer, new opening starts after it");
        }
    } else if (ev == CapEvent::Closed) {
        switch (state) {
        case WandState::Searching:
        case WandState::Preparing:
            attemptCancel();
            enterClosed("cap closed", now);
            break;
        case WandState::AwaitAck:
        case WandState::Choreo:
            closePending = true;
            reopenPending = false;
            Serial.println("[CAP] Closed during transfer, finishing it first");
            break;
        case WandState::Done:
            enterClosed("cap closed", now);
            break;
        case WandState::Closed:
            break;
        }
    }
}

void step(uint32_t now) {
    switch (state) {
    case WandState::Searching:
        if (attemptDeferred) {
            if (static_cast<int32_t>(now - nextAttemptAt) >= 0) startAttempt(now);
        } else if (attemptPoll(now)) {
            evaluateAttempt(now);
        }
        break;
    case WandState::Preparing:
        if (stripBusy()) break;
        if (resendPending) {
            resendPendingStart(action == dl::Action::Capture ? "tip settled, resend" : "tip raised, resend", now);
        } else {
            sendStart(action == dl::Action::Capture ? "tip settled" : "tip raised", now);
        }
        break;
    case WandState::AwaitAck:
        switch (retry.poll(now)) {
        case dl::StartRetry::Step::Resend:
            Serial.printf("[TXN %lu] Resend txn %u\n", static_cast<unsigned long>(now), startMsg.txn);
            radioSend(targetMac, &startMsg, sizeof(startMsg));
            break;
        case dl::StartRetry::Step::GaveUp:
            Serial.printf("[TXN] No ACK for txn %u after %u tries, kept as unconfirmed\n", startMsg.txn,
                          MaxStartTries);
            pending.remember(targetMac, startMsg, target, now);
            if (closePending) {
                Serial.println("[CUE] Fizzle skipped (cap closed)");
            } else {
                playCue(Cue::Fizzle);
            }
            endTransfer(WandState::Searching, "no ack", now, !closePending);
            break;
        default:
            break;
        }
        break;
    case WandState::Choreo:
        if (!stripBusy() && static_cast<int32_t>(now - choreoUntil) >= 0) {
            endTransfer(WandState::Done, "choreography done", now);
        }
        break;
    default:
        break;
    }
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
    warnDuplicateId();
}
}  // namespace

void flowBegin(uint32_t now) {
    txn = static_cast<uint16_t>(esp_random());
    if (txn == 0) txn = 1;
    dl::StackRecord rec;
    if (storeLoad(StackKey, rec) && stack.fromRecord(rec)) {
        Serial.printf("[WAND] Restored stack with %u lights\n", stack.count());
    } else {
        stack.clear();
        Serial.println("[WAND] Using empty stack");
    }
    stripShowStack(stack);
    settleTip(now);
    if (inputsCapOpen()) beginOpening(inputsGiveHeld(), "cap open at boot", now);
}

void flowUpdate(CapEvent ev, uint32_t now) {
    onCap(ev, now);
    drainRadio(now);
    if (trial) {
        if (attemptPoll(now)) logTrial();
        if (!attemptOpen()) startAttempt(millis());
    } else {
        step(now);
        chasePending(now);
    }
    const bool searching =
        state == WandState::Searching || state == WandState::Preparing || state == WandState::AwaitAck;
    dl::GlowMode glowMode = dl::GlowMode::Off;
    if (searching && !trial) {
        glowMode = dl::GlowMode::Breathe;
    } else if (state == WandState::Closed && !trial && inputsCapRaw()) {
        glowMode = dl::GlowMode::Steady;  // magnet has left but the open is not confirmed yet
    }
    stripTipGlow(glowMode);
    stripUpdate(millis(), stack);
}

const dl::LightStack &flowStack() { return stack; }

const char *flowStateName() { return stateName(state); }

bool flowTrialStart(uint32_t now) {
    if (state != WandState::Closed && state != WandState::Done) {
        Serial.printf("[TRIAL] Refused while %s; close the cap first\n", stateName(state));
        return false;
    }
    if (!trial) {
        trial = true;
        Serial.println("[TRIAL] started");
        if (!attemptOpen()) startAttempt(now);
    }
    return true;
}

void flowTrialStop() {
    if (!trial) return;
    trial = false;
    attemptCancel();
    Serial.println("[TRIAL] stopped");
}

void flowReset(bool broadcast, uint32_t now) {
    if (broadcast) {
        // Broadcasts get no MAC-layer ack, so send a few copies; lamps treat a repeat as a no-op.
        const dl::ResetMsg m = dl::makeMsg<dl::ResetMsg>(dl::kWandId);
        uint8_t ok = 0;
        for (uint8_t i = 0; i < ResetCopies; ++i) {
            if (i) delay(ResetGapMs);
            if (radioBroadcast(&m, sizeof(m))) ++ok;
        }
        Serial.printf("[WAND] RESET broadcast %u of %u sent\n", ok, ResetCopies);
    }
    flowTrialStop();
    attemptCancel();
    stripCancel();
    stack.clear();
    storeClear(StackKey);
    closePending = reopenPending = false;
    attemptDeferred = false;
    pending.clear();
    resendPending = false;
    action = dl::Action::None;
    stripShowStack(stack);
    Serial.println("[WAND] Stack reset");
    if (inputsCapOpen()) {
        beginOpening(inputsGiveHeld(), "reset, cap open", now);
    } else {
        setState(WandState::Closed, "reset");
    }
}

#endif  // DELUMINATOR_WAND
