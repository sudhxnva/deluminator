#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include <Arduino.h>
#include <ESP_I2S.h>
#include <math.h>

#include "audio.h"
#include "clips.h"

namespace {
constexpr uint32_t SampleRate = 48000;
constexpr size_t BlockFrames = SampleRate / 200;  // 5 ms
constexpr uint32_t FadeFrames = SampleRate / 100;  // 10 ms

I2SClass i2s;
QueueHandle_t cueQueue = nullptr;
int16_t stereo[BlockFrames][2];

// Recorded clip for a cue from clips.h (scripts/pcm_clip.py); nullptr means generate the cue.
const int16_t *clipFor(Cue c, size_t &frames) {
    frames = 0;
    switch (c) {
#ifdef DELUMINATOR_HAS_CLIP_CAPTURE
    case Cue::CaptureWhoosh: frames = kClipCaptureFrames; return kClipCapture;
#endif
#ifdef DELUMINATOR_HAS_CLIP_RELEASE
    case Cue::ReleaseWhoosh: frames = kClipReleaseFrames; return kClipRelease;
#endif
#ifdef DELUMINATOR_HAS_CLIP_AMBIGUOUS
    case Cue::Ambiguous: frames = kClipAmbiguousFrames; return kClipAmbiguous;
#endif
#ifdef DELUMINATOR_HAS_CLIP_EMPTY
    case Cue::Empty: frames = kClipEmptyFrames; return kClipEmpty;
#endif
#ifdef DELUMINATOR_HAS_CLIP_FIZZLE
    case Cue::Fizzle: frames = kClipFizzleFrames; return kClipFizzle;
#endif
    default: return nullptr;
    }
}

struct Playback {
    bool active = false;
    Cue cue = Cue::Empty;
    uint32_t pos = 0;
    uint32_t total = 0;
    const int16_t *clip = nullptr;
    float phase = 0;      // tone phase in cycles
    float lp = 0;         // low-pass state
    float lpA = 0;        // low-pass coefficient for the current block
    float lpGain = 0;     // output normalisation for the current block
    uint32_t rng = 0x12345678u;
    uint32_t rampLeft = 0;  // frames left in the click-free ramp-out of a replaced cue
    bool hasPending = false;
    Cue pending = Cue::Empty;
};

constexpr uint32_t RampFrames = SampleRate / 100;  // 10 ms
// Whoosh target level as output standard deviation; with the sine envelope the peaks
// sit near 1.0 and the hard clamp to +-1 keeps them at or below AudioPeak.
constexpr float WhooshStd = 0.3f;

uint32_t msFrames(uint32_t ms) { return SampleRate / 1000 * ms; }

// Uniform white noise in [-1, 1), variance 1/3.
float noise(uint32_t &s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return static_cast<int32_t>(s) * (1.0f / 2147483648.0f);
}

void start(Playback &p, Cue c) {
    p.active = true;
    p.cue = c;
    p.pos = 0;
    p.phase = 0;
    p.lp = 0;
    size_t frames = 0;
    p.clip = clipFor(c, frames);
    if (p.clip && frames) {
        p.total = frames;
        return;
    }
    p.clip = nullptr;
    switch (c) {
    case Cue::CaptureWhoosh:
    case Cue::ReleaseWhoosh: p.total = msFrames(LampFadeMs + FlightGapMs + TipFadeMs); break;
    case Cue::Ambiguous: p.total = msFrames(300); break;  // 100 on, 100 off, 100 on
    case Cue::Empty: p.total = msFrames(250); break;
    case Cue::Fizzle: p.total = msFrames(400); break;
    }
}

// Once per block: the expensive transcendental math for the whoosh sweep.
// One-pole y += a(x - y) on white noise of variance 1/3 has output variance (1/3) * a / (2 - a),
// so scaling by WhooshStd * sqrt(3) * sqrt((2 - a) / a) gives constant output std across the sweep.
void prepareBlock(Playback &p) {
    if (!p.active || p.clip) return;
    if (p.cue != Cue::CaptureWhoosh && p.cue != Cue::ReleaseWhoosh) return;
    const float t = static_cast<float>(p.pos) / static_cast<float>(p.total);
    const float u = p.cue == Cue::CaptureWhoosh ? t : 1.0f - t;
    const float cutoff = 4000.0f * powf(300.0f / 4000.0f, u);
    p.lpA = 1.0f - expf(-2.0f * static_cast<float>(M_PI) * cutoff / SampleRate);
    p.lpGain = WhooshStd * sqrtf(3.0f) * sqrtf((2.0f - p.lpA) / p.lpA);
}

// Next mono sample in [-1, 1] before the fade and peak scaling.
float generate(Playback &p) {
    const float t = static_cast<float>(p.pos) / static_cast<float>(p.total);  // 0..1
    switch (p.cue) {
    case Cue::CaptureWhoosh:
    case Cue::ReleaseWhoosh: {
        p.lp += p.lpA * (noise(p.rng) - p.lp);
        const float env = sinf(static_cast<float>(M_PI) * t);  // rise then fall
        return fmaxf(-1.0f, fminf(1.0f, p.lp * p.lpGain * env));
    }
    case Cue::Ambiguous: {
        const uint32_t third = p.total / 3;
        if (p.pos >= third && p.pos < 2 * third) return 0;
        // 10 ms edge ramp per beep so the gap does not click
        const uint32_t local = p.pos < third ? p.pos : p.pos - 2 * third;
        const uint32_t left = third - local;
        const float g = min(1.0f, static_cast<float>(min(local, left)) / FadeFrames);
        p.phase += 600.0f / SampleRate;
        p.phase -= floorf(p.phase);
        return sinf(2.0f * static_cast<float>(M_PI) * p.phase) * g;
    }
    case Cue::Empty:
        p.phase += 180.0f / SampleRate;
        p.phase -= floorf(p.phase);
        return sinf(2.0f * static_cast<float>(M_PI) * p.phase);
    case Cue::Fizzle:
        p.phase += (800.0f + (200.0f - 800.0f) * t) / SampleRate;
        p.phase -= floorf(p.phase);
        return sinf(2.0f * static_cast<float>(M_PI) * p.phase);
    }
    return 0;
}

void audioTask(void *) {
    Playback p;
    bool whooshFinished = false;
    bool stackLogged = false;
    uint32_t lastShortLogMs = 0;
    bool shortLogged = false;
    for (;;) {
        Cue next;
        while (xQueueReceive(cueQueue, &next, 0) == pdTRUE) {  // latest wins
            if (p.active) {
                if (!p.hasPending) p.rampLeft = min<uint32_t>(RampFrames, p.total - p.pos);
                p.hasPending = true;
                p.pending = next;
            } else {
                p.hasPending = false;  // drop any stale pending cue: latest wins
                p.rampLeft = 0;
                start(p, next);
            }
        }
        prepareBlock(p);

        for (auto &frame : stereo) {
            if (p.hasPending && !p.active) {  // old cue ended or finished ramping out
                p.hasPending = false;
                p.rampLeft = 0;
                start(p, p.pending);  // flags cleared first
                prepareBlock(p);
            }
            int16_t out = 0;
            if (p.active) {
                const float s = p.clip ? p.clip[p.pos] * (1.0f / 32767.0f) : generate(p);
                const uint32_t left = p.total - 1 - p.pos;
                float gain = min(1.0f, static_cast<float>(min(p.pos, left)) / FadeFrames);
                if (p.hasPending && p.rampLeft) {
                    gain *= static_cast<float>(p.rampLeft) / RampFrames;
                    if (--p.rampLeft == 0) p.active = false;
                }
                const float peak = static_cast<float>(p.clip ? ClipPeak : AudioPeak);
                const float v = fmaxf(-32767.0f, fminf(32767.0f, s * gain * peak));
                out = static_cast<int16_t>(v);
                if (p.active && ++p.pos >= p.total) {
                    p.active = false;
                    if (p.cue == Cue::CaptureWhoosh || p.cue == Cue::ReleaseWhoosh) whooshFinished = true;
                }
            }
            frame[0] = frame[1] = out;
        }
        const size_t wrote = i2s.write(reinterpret_cast<uint8_t *>(stereo), sizeof(stereo));
        if (wrote != sizeof(stereo)) {
            const uint32_t now = millis();
            if (!shortLogged || now - lastShortLogMs >= 2000) {
                shortLogged = true;
                lastShortLogMs = now;
                Serial.printf("[AUDIO] write short (%u of %u bytes)\n", static_cast<unsigned>(wrote),
                              static_cast<unsigned>(sizeof(stereo)));
            }
            vTaskDelay(1);  // do not spin the core
        }
        if (!stackLogged && whooshFinished) {
            stackLogged = true;
            Serial.printf("[AUDIO] stack high-water mark %u bytes free\n",
                          static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        }
    }
}
}  // namespace

bool audioBegin() {
    cueQueue = xQueueCreate(2, sizeof(Cue));
    if (!cueQueue) return false;
    i2s.setPins(I2sBclkPin, I2sWsPin, I2sDoutPin);
    i2s.setTimeout(20);
    if (!i2s.begin(I2S_MODE_STD, SampleRate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
        vQueueDelete(cueQueue);
        cueQueue = nullptr;
        return false;
    }
    if (xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 2, nullptr, 0) != pdPASS) {
        i2s.end();
        vQueueDelete(cueQueue);
        cueQueue = nullptr;
        return false;
    }
    return true;
}

void audioPlay(Cue c) {
    if (!cueQueue) return;
    if (xQueueSend(cueQueue, &c, 0) != pdTRUE) {  // full: drop the oldest, keep the newest
        Cue old;
        xQueueReceive(cueQueue, &old, 0);
        xQueueSend(cueQueue, &c, 0);
    }
}

#endif  // DELUMINATOR_WAND
