#include "../../Config.h"

#ifdef DELUMINATOR_LAMP

#include <Adafruit_NeoPixel.h>

#include "ring.h"

namespace {
Adafruit_NeoPixel pixels(RingPixels, RingPin, NEO_GRB + NEO_KHZ800);
bool fading = false;
dl::Rgb fadeFrom{0, 0, 0};
dl::Rgb fadeTo{0, 0, 0};
uint32_t fadeStart = 0;
uint32_t fadeDelay = 0;
uint32_t fadeDuration = 0;

void output(dl::Rgb c) {
    const dl::Rgb s = dl::scaleColor(c, RingBrightness);
    pixels.fill(pixels.Color(s.r, s.g, s.b));
    pixels.show();
}
}  // namespace

void ringBegin() {
    pixels.begin();
    pixels.clear();
    pixels.show();
}

void ringShow(dl::Rgb c) {
    fading = false;
    output(c);
}

void ringFade(dl::Rgb from, dl::Rgb to, uint32_t delayMs, uint32_t durationMs, uint32_t now) {
    fadeFrom = from;
    fadeTo = to;
    fadeStart = now;
    fadeDelay = delayMs;
    fadeDuration = durationMs;
    fading = true;
    output(from);
}

void ringUpdate(uint32_t now) {
    if (!fading) return;
    const uint32_t elapsed = now - fadeStart;
    if (elapsed < fadeDelay) return;
    const uint32_t t = elapsed - fadeDelay;
    if (t >= fadeDuration) {
        fading = false;
        output(fadeTo);
        return;
    }
    output(dl::lerpColor(fadeFrom, fadeTo, static_cast<uint16_t>(t), static_cast<uint16_t>(fadeDuration)));
}

bool ringBusy() { return fading; }

#endif  // DELUMINATOR_LAMP
