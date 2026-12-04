#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include <Adafruit_NeoPixel.h>

#include "strip.h"

namespace {
// Logical display positions: 0-3 are the side slots, 4 is the tip. Each maps to one
// or more physical pixels on the chain (see StackPixels / TipPixels in Config.h).
constexpr uint8_t Positions = 5;
constexpr uint8_t TipPixel = Positions - 1;
constexpr uint8_t PixelsPerSlot = StackPixels / TipPixel;
constexpr uint32_t MinShowIntervalMs = 15;
constexpr uint32_t PulsePeriodMs = 1500;
constexpr uint8_t PulsePeak = 12;  // final output level of the dim white pulse (about 5%)

Adafruit_NeoPixel pixels(StripPixels, StripPin, NEO_GRB + NEO_KHZ800);
dl::Rgb shown[Positions];
bool haveShown = false;
uint32_t lastShowMs = 0;
dl::GlowMode glowMode = dl::GlowMode::Off;
dl::TipGlow glow(PulsePeak, TipGlowFadeMs, PulsePeriodMs);

bool fading = false;
dl::Rgb fadeFrom{0, 0, 0};
dl::Rgb fadeTo{0, 0, 0};
uint32_t fadeStart = 0;
uint32_t fadeDelay = 0;
uint32_t fadeDuration = 0;

bool moving = false;
dl::Rgb moveColor{0, 0, 0};
uint8_t moveFrom = 0;
uint8_t moveTo = 0;
uint32_t moveStart = 0;

// Builds the frame in final output levels, then pushes it if it changed.
void render(uint32_t now, const dl::LightStack &s, bool force) {
    dl::Rgb frame[Positions];
    for (uint8_t i = 0; i < Positions; ++i) {
        frame[i] = dl::scaleColor(i == TipPixel ? s.tip() : s.side(i), StripBrightness);
    }

    if (fading) {
        const uint32_t elapsed = now - fadeStart;
        if (elapsed >= fadeDelay + fadeDuration) {
            fading = false;
        } else {
            dl::Rgb c = fadeFrom;
            if (elapsed >= fadeDelay) {
                c = dl::lerpColor(fadeFrom, fadeTo, static_cast<uint16_t>(elapsed - fadeDelay),
                                  static_cast<uint16_t>(fadeDuration));
            }
            frame[TipPixel] = dl::scaleColor(c, StripBrightness);
        }
    }

    if (moving) {
        const uint8_t steps = moveFrom > moveTo ? moveFrom - moveTo : moveTo - moveFrom;
        const uint32_t elapsed = now - moveStart;
        if (elapsed >= static_cast<uint32_t>(steps) * MoveStepMs) {
            moving = false;
        } else {
            const uint8_t k = static_cast<uint8_t>(elapsed / MoveStepMs);
            const uint8_t pos = moveFrom > moveTo ? moveFrom - k : moveFrom + k;
            frame[moveFrom] = dl::Rgb{0, 0, 0};
            frame[moveTo] = dl::Rgb{0, 0, 0};
            frame[pos] = dl::scaleColor(moveColor, StripBrightness);
        }
    }

    if (!s.tipLit() && !fading && !moving) {
        const uint8_t level = glow.update(glowMode, now);
        if (level) frame[TipPixel] = dl::Rgb{level, level, level};
    } else {
        // The tip is showing a color; the glow starts again from dark afterwards.
        glow.reset();
    }

    bool changed = !haveShown;
    for (uint8_t i = 0; i < Positions && !changed; ++i) changed = frame[i] != shown[i];
    if (!changed) return;
    if (!force && static_cast<uint32_t>(now - lastShowMs) < MinShowIntervalMs) return;

    for (uint8_t i = 0; i < Positions; ++i) shown[i] = frame[i];
    for (uint8_t p = 0; p < StripPixels; ++p) {
        const dl::Rgb &c = frame[p < StackPixels ? p / PixelsPerSlot : TipPixel];
        pixels.setPixelColor(p, pixels.Color(c.r, c.g, c.b));
    }
    pixels.show();
    haveShown = true;
    lastShowMs = now;
}
}  // namespace

void stripBegin() {
    pixels.begin();
    pixels.clear();
    pixels.show();
    haveShown = false;
}

void stripShowStack(const dl::LightStack &s) { render(millis(), s, true); }

void stripTipGlow(dl::GlowMode mode) { glowMode = mode; }

void stripTipFade(dl::Rgb from, dl::Rgb to, uint32_t delayMs, uint32_t durationMs, uint32_t now) {
    fadeFrom = from;
    fadeTo = to;
    fadeStart = now;
    fadeDelay = delayMs;
    fadeDuration = durationMs;
    fading = true;
    moving = false;  // single owner of the tip: a new fade ends any move
}

void stripMoveDown(dl::Rgb c, uint8_t toSlot, uint32_t now) {
    moveColor = c;
    moveFrom = TipPixel;
    moveTo = toSlot;
    moveStart = now;
    moving = true;
    fading = false;  // a move cancels any fade, the stack is already updated
}

void stripMoveUp(dl::Rgb c, uint8_t fromSlot, uint32_t now) {
    moveColor = c;
    moveFrom = fromSlot;
    moveTo = TipPixel;
    moveStart = now;
    moving = true;
    fading = false;  // a move cancels any fade, the stack is already updated
}

void stripCancel() {
    fading = false;
    moving = false;
    haveShown = false;  // next update redraws from the stack
}

void stripUpdate(uint32_t now, const dl::LightStack &s) { render(now, s, false); }

bool stripBusy() { return fading || moving; }

#endif  // DELUMINATOR_WAND
