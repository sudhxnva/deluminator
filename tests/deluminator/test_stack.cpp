#include "check.h"
#include "core/color.h"
#include "core/debounce.h"
#include "core/decision.h"
#include "core/stack.h"

using dl::Rgb;

static const Rgb kOff = {0, 0, 0};
static const Rgb kA = {255, 0, 0};
static const Rgb kB = {0, 255, 0};
static const Rgb kC = {0, 0, 255};

void test_mix_red_blue_is_purple() {
    CHECK(dl::mixColors({255, 0, 0}, {0, 0, 255}) == (Rgb{255, 0, 255}));
}

void test_mix_red_green_is_yellow() {
    CHECK(dl::mixColors({255, 0, 0}, {0, 255, 0}) == (Rgb{255, 255, 0}));
}

void test_mix_with_off_and_both_off() {
    CHECK(dl::mixColors({0, 0, 200}, {0, 0, 0}) == (Rgb{0, 0, 255}));
    CHECK(dl::mixColors(kOff, kOff) == kOff);
}

void test_lerp_endpoints_and_mid() {
    const Rgb from = {0, 0, 0}, to = {200, 100, 0};
    CHECK(dl::lerpColor(from, to, 0, 2) == from);
    CHECK(dl::lerpColor(from, to, 2, 2) == to);
    CHECK(dl::lerpColor(from, to, 9, 2) == to);
    CHECK(dl::lerpColor(from, to, 1, 2) == (Rgb{100, 50, 0}));
}

void test_stack_capture_settle_lifo() {
    dl::LightStack s;
    uint8_t slot = 9;
    CHECK(s.capture(kA));
    CHECK(s.settle(slot));
    CHECK(slot == 0);
    CHECK(s.capture(kB));
    CHECK(s.settle(slot));
    CHECK(slot == 1);
    CHECK(s.raiseTop(slot));
    CHECK(slot == 1);
    CHECK(s.tip() == kB);
    Rgb out = kOff;
    CHECK(s.takeTip(out));
    CHECK(out == kB);
    CHECK(s.count() == 1);
}

static void fillSide(dl::LightStack &s) {
    uint8_t slot;
    for (int i = 0; i < 4; ++i) {
        CHECK(s.capture(kA));
        CHECK(s.settle(slot));
    }
}

void test_stack_fifth_capture_stays_on_tip() {
    dl::LightStack s;
    fillSide(s);
    uint8_t slot;
    CHECK(s.capture(kC));
    CHECK(!s.settle(slot));
    CHECK(s.full());
    CHECK(s.tipLit());
}

void test_stack_capture_rejected_when_full() {
    dl::LightStack s;
    fillSide(s);
    CHECK(s.capture(kC));
    CHECK(!s.capture(kB));
    CHECK(s.tip() == kC);
    CHECK(s.count() == 5);
}

void test_stack_capture_rejected_when_tip_lit() {
    dl::LightStack s;
    CHECK(s.capture(kA));
    CHECK(!s.capture(kB));
    CHECK(s.tip() == kA);
    CHECK(s.count() == 1);
}

void test_stack_record_round_trip() {
    dl::LightStack s;
    uint8_t slot;
    CHECK(s.capture(kA));
    CHECK(s.settle(slot));
    CHECK(s.capture(kB));
    CHECK(s.settle(slot));
    CHECK(s.capture(kC));
    const dl::StackRecord r = s.toRecord();
    CHECK(sizeof(r) == 18);
    dl::LightStack t;
    CHECK(t.fromRecord(r));
    CHECK(t.sideCount() == 2);
    CHECK(t.side(0) == kA);
    CHECK(t.side(1) == kB);
    CHECK(t.tipLit() && t.tip() == kC);
    dl::StackRecord bad = r;
    bad.version = 2;
    CHECK(!t.fromRecord(bad));
    bad = r;
    bad.sideCount = 5;
    CHECK(!t.fromRecord(bad));
    bad = r;
    bad.tipLit = 2;
    CHECK(!t.fromRecord(bad));
    CHECK(t.sideCount() == 2);
}

void test_decide_table() {
    using dl::Outcome;
    dl::LightStack empty, part, full;
    uint8_t slot;
    CHECK(part.capture(kA));
    CHECK(part.settle(slot));
    fillSide(full);
    CHECK(full.capture(kC));
    CHECK(dl::decide(true, empty, false) == Outcome::Capture);
    CHECK(dl::decide(true, part, false) == Outcome::Capture);
    CHECK(dl::decide(true, part, true) == Outcome::Merge);
    CHECK(dl::decide(true, empty, true) == Outcome::EmptyCue);
    CHECK(dl::decide(true, full, false) == Outcome::Merge);  // decide_full_lit_merges
    CHECK(dl::decide(true, full, true) == Outcome::Merge);
    CHECK(dl::decide(false, part, false) == Outcome::Release);
    CHECK(dl::decide(false, empty, false) == Outcome::EmptyCue);
}

void test_debounce_ignores_bounce() {
    dl::Debouncer d(50);
    d.reset(false, 0);
    CHECK(!d.update(true, 0));
    CHECK(!d.update(false, 20));
    CHECK(!d.update(true, 30));
    CHECK(!d.update(true, 79));
    CHECK(!d.state());
    CHECK(d.update(true, 80));
    CHECK(d.state());
    CHECK(!d.update(true, 200));
}

// Separate holds per direction: rising to true takes 150 ms, falling back to false takes 100 ms.
void test_debounce_per_direction_holds() {
    dl::Debouncer d(150, 100);
    d.reset(false, 0);
    CHECK(!d.update(true, 0));
    CHECK(!d.update(true, 149));
    CHECK(d.update(true, 150));
    CHECK(d.state());
    CHECK(!d.update(false, 200));
    CHECK(!d.update(true, 250));  // a wobble back restarts the close hold
    CHECK(!d.update(false, 260));
    CHECK(!d.update(false, 359));
    CHECK(d.update(false, 360));
    CHECK(!d.state());
}

static dl::LightStack sampleStack() {
    dl::LightStack s;
    uint8_t slot;
    s.capture(kA);
    s.settle(slot);
    s.capture(kB);
    s.settle(slot);
    s.capture(kC);
    return s;
}

static void checkSampleUnchanged(const dl::LightStack &t) {
    CHECK(t.sideCount() == 2);
    CHECK(t.side(0) == kA);
    CHECK(t.side(1) == kB);
    CHECK(t.tipLit() && t.tip() == kC);
}

void test_stack_record_bad_version() {
    dl::LightStack t = sampleStack();
    dl::StackRecord r = sampleStack().toRecord();
    r.version = 0;
    CHECK(!t.fromRecord(r));
    checkSampleUnchanged(t);
}

void test_stack_record_bad_count() {
    dl::LightStack t = sampleStack();
    dl::StackRecord r = sampleStack().toRecord();
    r.sideCount = 5;
    CHECK(!t.fromRecord(r));
    checkSampleUnchanged(t);
}
