#include <string.h>

#include "check.h"
#include "core/wand_logic.h"

static dl::HelloMsg hello(uint8_t lamp, uint16_t session, uint8_t frames, uint8_t level) {
    dl::HelloMsg m = dl::makeMsg<dl::HelloMsg>(lamp);
    m.session = session;
    m.framesHeard = frames;
    m.weakestLevel = level;
    return m;
}

static const uint8_t kMac[6] = {1, 2, 3, 4, 5, 6};
static const uint8_t kMac2[6] = {1, 2, 3, 4, 5, 7};

struct Mac {
    uint8_t b[6];
};

static Mac macFor(uint8_t n) { return Mac{{1, 2, 3, 4, 5, n}}; }

void test_selector_single_reply_selected() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(s.result().kind == dl::Pick::None);
    CHECK(s.add(hello(1, 42, 1, 3), kMac));
    dl::PickResult r = s.result();
    CHECK(r.kind == dl::Pick::Selected);
    CHECK(r.hello.h.lamp == 1);
    CHECK(memcmp(r.mac, kMac, 6) == 0);
    CHECK(s.replyCount() == 1);
}

void test_selector_clear_frame_margin() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(s.add(hello(1, 42, 3, 2), kMac));
    CHECK(s.add(hello(2, 42, 5, 2), kMac2));
    dl::PickResult r = s.result();
    CHECK(r.kind == dl::Pick::Selected);
    CHECK(r.hello.h.lamp == 2);
}

void test_selector_close_counts_ambiguous() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(s.add(hello(1, 42, 5, 2), kMac));
    CHECK(s.add(hello(2, 42, 4, 2), kMac2));
    CHECK(s.result().kind == dl::Pick::Ambiguous);
}

void test_selector_weaker_level_wins() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(s.add(hello(1, 42, 5, 3), kMac));
    CHECK(s.add(hello(2, 42, 2, 1), kMac2));
    dl::PickResult r = s.result();
    CHECK(r.kind == dl::Pick::Selected);
    CHECK(r.hello.h.lamp == 2);
}

void test_selector_rejects_stale_session() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(!s.add(hello(1, 41, 5, 1), kMac));
    CHECK(!s.add(hello(0, 42, 5, 1), kMac));
    CHECK(s.result().kind == dl::Pick::None);
    CHECK(s.replyCount() == 0);
}

void test_selector_rejects_duplicate_lamp() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(s.add(hello(1, 42, 5, 1), kMac));
    CHECK(!s.add(hello(1, 42, 4, 1), kMac));
    CHECK(s.replyCount() == 1);
    CHECK(s.duplicateLamp() == 0);
    CHECK(s.result().kind == dl::Pick::Selected);
}

void test_selector_dedups_by_mac() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(s.add(hello(1, 42, 5, 1), kMac));
    CHECK(!s.add(hello(2, 42, 5, 1), kMac));  // same radio, so the same lamp
    CHECK(s.replyCount() == 1);
}

void test_selector_same_id_two_macs_ambiguous() {
    dl::Selector s(2);
    s.begin(42);
    CHECK(s.add(hello(1, 42, 5, 1), kMac));
    CHECK(s.add(hello(1, 42, 1, 3), kMac2));
    CHECK(s.replyCount() == 2);
    CHECK(s.duplicateLamp() == 1);
    // Even a clear frame margin is not trusted: the wand cannot tell the two lamps apart by ID.
    CHECK(s.result().kind == dl::Pick::Ambiguous);
    s.begin(43);
    CHECK(s.duplicateLamp() == 0);
    CHECK(s.add(hello(1, 43, 5, 1), kMac));
    CHECK(s.result().kind == dl::Pick::Selected);
}

void test_selector_caps_replies() {
    dl::Selector s(2);
    s.begin(42);
    for (uint8_t i = 1; i <= 8; i++) CHECK(s.add(hello(i, 42, 1, 1), macFor(i).b));
    CHECK(!s.add(hello(9, 42, 1, 1), macFor(9).b));
    CHECK(s.replyCount() == 8);
    s.begin(43);
    CHECK(s.replyCount() == 0);
}

void test_retry_resends_then_gives_up() {
    dl::StartRetry r(40, 5);
    CHECK(r.poll(0) == dl::StartRetry::Step::Idle);
    r.begin(7, 0);
    CHECK(r.poll(39) == dl::StartRetry::Step::Wait);
    CHECK(r.poll(40) == dl::StartRetry::Step::Resend);
    CHECK(r.poll(41) == dl::StartRetry::Step::Wait);
    CHECK(r.poll(80) == dl::StartRetry::Step::Resend);
    CHECK(r.poll(120) == dl::StartRetry::Step::Resend);
    CHECK(r.poll(160) == dl::StartRetry::Step::Resend);
    CHECK(r.poll(200) == dl::StartRetry::Step::GaveUp);
    CHECK(r.poll(240) == dl::StartRetry::Step::Idle);
}

void test_retry_ack_matching_only() {
    dl::StartRetry r(40, 5);
    r.begin(7, 0);
    CHECK(!r.onAck(8));
    CHECK(r.onAck(7));
    CHECK(r.poll(40) == dl::StartRetry::Step::Idle);
    CHECK(!r.onAck(7));
}

void test_cue_limiter_rate_limits() {
    dl::CueLimiter c(2000);
    CHECK(c.allow(1, 0));
    CHECK(!c.allow(1, 1999));
    CHECK(c.allow(2, 1999));
    CHECK(c.allow(1, 2000));
    c.reset();
    CHECK(c.allow(1, 2001));
}

// A START that gave up without an ACK may still have been applied by the lamp. The wand keeps it
// so a late ACK, or a resend of the same txn, settles what happened instead of a fresh decision.
void test_pending_start_matches_late_ack_and_lamp() {
    dl::PendingStart p;
    CHECK(!p.active());
    CHECK(!p.matchesAck(kMac, 7));
    CHECK(!p.isLamp(kMac));
    dl::StartMsg m = dl::makeMsg<dl::StartMsg>(dl::kWandId);
    m.txn = 7;
    m.action = dl::Action::Release;
    dl::HelloMsg target = hello(1, 42, 5, 1);
    p.remember(kMac, m, target, 0);
    CHECK(p.active());
    CHECK(p.matchesAck(kMac, 7));
    CHECK(!p.matchesAck(kMac, 8));
    CHECK(!p.matchesAck(kMac2, 7));
    CHECK(p.isLamp(kMac));
    CHECK(!p.isLamp(kMac2));
    CHECK(p.msg().txn == 7);
    CHECK(p.msg().action == dl::Action::Release);
    CHECK(p.target().h.lamp == 1);
    CHECK(memcmp(p.mac(), kMac, 6) == 0);
    p.clear();
    CHECK(!p.active());
    CHECK(!p.matchesAck(kMac, 7));
    CHECK(!p.isLamp(kMac));
}

// The wand chases an unconfirmed START over the radio on a fixed interval until a limit.
void test_pending_start_resend_schedule() {
    dl::PendingStart p;
    CHECK(!p.dueResend(1000, 250));
    CHECK(!p.expired(1000, 10000));
    dl::StartMsg m = dl::makeMsg<dl::StartMsg>(dl::kWandId);
    m.txn = 9;
    p.remember(kMac, m, hello(1, 42, 5, 1), 1000);
    CHECK(!p.dueResend(1249, 250));
    CHECK(p.dueResend(1250, 250));
    CHECK(!p.dueResend(1250, 250));  // the check that fires also restarts the interval
    CHECK(!p.dueResend(1499, 250));
    CHECK(p.dueResend(1500, 250));
    CHECK(!p.expired(10999, 10000));
    CHECK(p.expired(11000, 10000));
    p.clear();
    CHECK(!p.dueResend(20000, 250));
    CHECK(!p.expired(20000, 10000));
}
