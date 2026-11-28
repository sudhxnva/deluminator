#include <string.h>

#include "check.h"
#include "core/lamp_logic.h"

using dl::Action;
using dl::AckResult;
using dl::Rgb;

static const Rgb kOff = {0, 0, 0};
static const Rgb kRed = {255, 0, 0};
static const Rgb kGreen = {0, 255, 0};
static const Rgb kBlue = {0, 0, 255};

static dl::StartMsg startMsg(uint16_t txn, Action a, uint8_t expectLit, Rgb color) {
    dl::StartMsg m = dl::makeMsg<dl::StartMsg>(dl::kWandId);
    m.txn = txn;
    m.action = a;
    m.expectLit = expectLit;
    m.color = color;
    return m;
}

void test_collector_counts_and_weakest() {
    dl::HelloCollector c(150, 5);
    uint16_t s = 0;
    uint8_t frames = 0, weakest = 0;
    c.onFrame(7, 3, 0);
    c.onFrame(7, 1, 85);
    c.onFrame(7, 2, 170);
    CHECK(!c.poll(300, s, frames, weakest));
    CHECK(c.poll(320, s, frames, weakest));
    CHECK(s == 7 && frames == 3 && weakest == 1);
    CHECK(!c.poll(400, s, frames, weakest));
}

void test_collector_ignores_reported_session() {
    dl::HelloCollector c(150, 5);
    uint16_t s = 0;
    uint8_t frames = 0, weakest = 0;
    c.onFrame(7, 3, 0);
    CHECK(c.poll(200, s, frames, weakest));
    c.onFrame(7, 0, 500);
    CHECK(!c.poll(700, s, frames, weakest));
}

void test_collector_new_session_replaces() {
    dl::HelloCollector c(150, 5);
    uint16_t s = 0;
    uint8_t frames = 0, weakest = 0;
    c.onFrame(8, 4, 0);
    c.onFrame(9, 2, 50);
    CHECK(c.poll(200, s, frames, weakest));
    CHECK(s == 9 && frames == 1 && weakest == 2);
}

void test_collector_tolerates_missed_frame() {
    // Frame at 170 ms is missed: a 170 ms gap must not end the burst early.
    dl::HelloCollector c(200, 5);
    uint16_t s = 0;
    uint8_t frames = 0, weakest = 0;
    c.onFrame(5, 0, 0);
    c.onFrame(5, 0, 85);
    CHECK(!c.poll(254, s, frames, weakest));
    c.onFrame(5, 0, 255);
    c.onFrame(5, 0, 340);
    CHECK(!c.poll(539, s, frames, weakest));
    CHECK(c.poll(540, s, frames, weakest));
    CHECK(s == 5 && frames == 4 && weakest == 0);
    c.onFrame(5, 0, 600);
    CHECK(!c.poll(900, s, frames, weakest));
}

void test_collector_reports_early_at_frame_count() {
    dl::HelloCollector c(200, 5);
    uint16_t s = 0;
    uint8_t frames = 0, weakest = 0;
    for (uint32_t i = 0; i < 4; i++) c.onFrame(6, 2, i * 85);
    CHECK(!c.poll(340, s, frames, weakest));
    c.onFrame(6, 1, 340);
    CHECK(c.poll(340, s, frames, weakest));
    CHECK(s == 6 && frames == 5 && weakest == 1);
    c.onFrame(6, 0, 425);  // a late duplicate of the same session is ignored
    CHECK(!c.poll(700, s, frames, weakest));
}

void test_lamp_capture_then_duplicate() {
    dl::LampController l(2, {true, kRed});
    const dl::StartMsg m = startMsg(10, Action::Capture, 1, kRed);
    dl::StartOutcome o = l.handleStart(m);
    CHECK(o.ack.result == AckResult::Ok);
    CHECK(o.ack.txn == 10 && o.ack.h.lamp == 2);
    CHECK(o.startFade && o.action == Action::Capture);
    CHECK(o.from.lit && o.from.color == kRed);
    CHECK(!o.to.lit && o.to.color == kOff);
    CHECK(!l.state().lit);
    dl::StartOutcome d = l.handleStart(m);
    CHECK(memcmp(&d.ack, &o.ack, sizeof(o.ack)) == 0);
    CHECK(!d.startFade);
    CHECK(!l.state().lit);
}

void test_lamp_release_and_merge() {
    dl::LampController l(3, {false, kOff});
    dl::StartOutcome o = l.handleStart(startMsg(11, Action::Release, 0, kBlue));
    CHECK(o.ack.result == AckResult::Ok && o.startFade);
    CHECK(l.state().lit && l.state().color == kBlue);
    o = l.handleStart(startMsg(12, Action::Merge, 1, kRed));
    CHECK(o.ack.result == AckResult::Ok && o.startFade);
    CHECK(l.state().lit && l.state().color == (Rgb{255, 0, 255}));
    CHECK(o.ack.lit == 1 && o.ack.color == (Rgb{255, 0, 255}));
}

void test_lamp_rejects_mismatch() {
    dl::LampController l(1, {true, kGreen});
    dl::StartOutcome o = l.handleStart(startMsg(13, Action::Release, 0, kBlue));
    CHECK(o.ack.result == AckResult::Rejected && !o.startFade);
    CHECK(l.state().lit && l.state().color == kGreen);
    o = l.handleStart(startMsg(14, Action::Capture, 0, kRed));
    CHECK(o.ack.result == AckResult::Rejected && !o.startFade);
    CHECK(l.state().lit && l.state().color == kGreen);
    // Release of an off color is rejected on a dark lamp.
    dl::LampController d(1, {false, kOff});
    o = d.handleStart(startMsg(15, Action::Release, 0, kOff));
    CHECK(o.ack.result == AckResult::Rejected && !d.state().lit);
}

void test_lamp_rejects_invalid_action() {
    dl::LampController l(1, {true, kGreen});
    dl::StartOutcome o = l.handleStart(startMsg(30, Action::None, 1, kRed));
    CHECK(o.ack.result == AckResult::Rejected && !o.startFade);
    o = l.handleStart(startMsg(31, static_cast<Action>(9), 1, kRed));
    CHECK(o.ack.result == AckResult::Rejected && !o.startFade);
    CHECK(l.state().lit && l.state().color == kGreen);
}

void test_lamp_duplicate_rejection_repeats() {
    dl::LampController l(1, {true, kGreen});
    const dl::StartMsg m = startMsg(16, Action::Release, 0, kBlue);
    dl::StartOutcome a = l.handleStart(m);
    dl::StartOutcome b = l.handleStart(m);
    CHECK(a.ack.result == AckResult::Rejected && b.ack.result == AckResult::Rejected);
    CHECK(memcmp(&a.ack, &b.ack, sizeof(a.ack)) == 0);
}

void test_lamp_duplicate_after_restore() {
    dl::LampController a(2, {true, kRed});
    const dl::StartMsg m = startMsg(20, Action::Capture, 1, kRed);
    dl::StartOutcome first = a.handleStart(m);
    CHECK(first.ack.result == AckResult::Ok);
    dl::LampController b(2, {true, kBlue});
    CHECK(b.fromRecord(a.toRecord()));
    dl::StartOutcome o = b.handleStart(m);
    CHECK(o.ack.result == AckResult::Ok && !o.startFade);
    CHECK(memcmp(&o.ack, &first.ack, sizeof(o.ack)) == 0);
    CHECK(!b.state().lit);
}

void test_lamp_reset_forgets_txn() {
    dl::LampController l(2, {true, kRed});
    const dl::StartMsg m = startMsg(40, Action::Capture, 1, kRed);
    CHECK(l.handleStart(m).startFade);
    l.reset();
    CHECK(l.state().lit && l.state().color == kRed);
    CHECK(l.handleStart(m).startFade);
}

void test_lamp_record_bad_version() {
    dl::LampController l(2, {true, kRed});
    dl::LampRecord r = l.toRecord();
    CHECK(sizeof(r) == 18);
    r.version = 9;
    r.lit = 0;
    CHECK(!l.fromRecord(r));
    CHECK(l.state().lit && l.state().color == kRed);
    r = l.toRecord();
    r.lit = 2;
    CHECK(!l.fromRecord(r));
    r = l.toRecord();
    r.hasTxn = 2;
    CHECK(!l.fromRecord(r));
    CHECK(l.state().lit && l.state().color == kRed);
}

void test_lamp_hello_uses_state() {
    dl::LampController l(3, {true, kBlue});
    dl::HelloMsg h = l.makeHello(77, 4, 2);
    CHECK(h.h.lamp == 3 && h.h.type == dl::MsgType::Hello);
    CHECK(h.session == 77 && h.framesHeard == 4 && h.weakestLevel == 2);
    CHECK(h.lit == 1 && h.color == kBlue);
}
