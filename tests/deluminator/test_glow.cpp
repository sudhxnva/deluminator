#include "check.h"
#include "core/glow.h"

// Peak 12, 300 ms fade, 1500 ms breath period.
static dl::TipGlow glow() { return dl::TipGlow(12, 300, 1500); }

void test_glow_fades_in_and_out() {
    dl::TipGlow g = glow();
    CHECK(g.update(dl::GlowMode::Off, 0) == 0);
    CHECK(g.update(dl::GlowMode::Steady, 0) == 0);  // no jump on the first frame
    CHECK(g.update(dl::GlowMode::Steady, 150) == 6);
    CHECK(g.update(dl::GlowMode::Steady, 300) == 12);
    CHECK(g.update(dl::GlowMode::Steady, 1000) == 12);
    CHECK(g.update(dl::GlowMode::Off, 1150) == 6);
    CHECK(g.update(dl::GlowMode::Off, 1300) == 0);
}

void test_glow_breath_starts_at_peak() {
    dl::TipGlow g = glow();
    g.update(dl::GlowMode::Steady, 0);
    g.update(dl::GlowMode::Steady, 300);
    CHECK(g.update(dl::GlowMode::Breathe, 300) == 12);  // continues from the steady peak
    CHECK(g.update(dl::GlowMode::Breathe, 300 + 750) == 0);
    CHECK(g.update(dl::GlowMode::Breathe, 300 + 1500) == 12);
}

void test_glow_breath_from_dark_never_jumps() {
    dl::TipGlow g = glow();
    g.update(dl::GlowMode::Off, 0);
    uint8_t last = g.update(dl::GlowMode::Breathe, 0);
    CHECK(last == 0);
    // At 1 ms steps the level may move at most one step at a time.
    for (uint32_t t = 1; t < 4000; ++t) {
        const uint8_t v = g.update(dl::GlowMode::Breathe, t);
        CHECK(v <= last + 1 && last <= v + 1);
        last = v;
    }
}

void test_glow_reset_goes_dark() {
    dl::TipGlow g = glow();
    g.update(dl::GlowMode::Steady, 0);
    g.update(dl::GlowMode::Steady, 300);
    g.reset();
    CHECK(g.update(dl::GlowMode::Steady, 310) == 0);
}
