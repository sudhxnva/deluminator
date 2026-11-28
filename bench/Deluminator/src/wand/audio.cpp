#include "../../Config.h"

#ifdef DELUMINATOR_WAND

#include <Arduino.h>
#include <ESP_I2S.h>
#include <math.h>

#include "audio.h"

namespace {
constexpr uint32_t SampleRate = 48000;
constexpr size_t BlockFrames = SampleRate / 200;  // 5 ms
constexpr uint32_t FadeFrames = SampleRate / 100;  // 10 ms

I2SClass i2s;
QueueHandle_t cueQueue = nullptr;
int16_t stereo[BlockFrames][2];

// Task 11 supplies recorded clips; nullptr means generate the cue.
const int16_t *clipFor(Cue, size_t &frames) {
    frames = 0;
    return nullptr;
}

struct Playback {
    bool active = false;
    Cue cue = Cue::Empty;
    uint32_t pos = 0;
    uint32_t total = 0;
    const int16_t *clip = nullptr;
    float phase = 0;  // tone phase in cycles
    float lp = 0;     // low-pass state
    uint32_t rng = 0x12345678u;
};

uint32_t msFrames(uint32_t ms) { return SampleRate / 1000 * ms; }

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

// Next mono sample in [-1, 1] before the fade and peak scaling.
float generate(Playback &p) {
    const float t = static_cast<float>(p.pos) / static_cast<float>(p.total);  // 0..1
    switch (p.cue) {
    case Cue::CaptureWhoosh:
    case Cue::ReleaseWhoosh: {
        const float u = p.cue == Cue::CaptureWhoosh ? t : 1.0f - t;
        const float cutoff = 4000.0f * powf(300.0f / 4000.0f, u);
        const float a = 1.0f - expf(-2.0f * static_cast<float>(M_PI) * cutoff / SampleRate);
        p.lp += a * (noise(p.rng) - p.lp);
        const float env = sinf(static_cast<float>(M_PI) * t);  // rise then fall
        return p.lp * env * 3.0f;                              // low-pass cuts level; make up gain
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
    for (;;) {
        Cue next;
        while (xQueueReceive(cueQueue, &next, 0) == pdTRUE) start(p, next);  // latest wins

        for (auto &frame : stereo) {
            int16_t out = 0;
            if (p.active) {
                float s;
                if (p.clip) {
                    s = p.clip[p.pos] * (1.0f / 32768.0f);
                } else {
                    s = generate(p);
                }
                const uint32_t left = p.total - 1 - p.pos;
                const float fade = min(1.0f, static_cast<float>(min(p.pos, left)) / FadeFrames);
                float v = s * fade * static_cast<float>(AudioPeak);
                if (p.clip) v = s * fade * 32768.0f;  // clips carry their own level
                v = fmaxf(-32767.0f, fminf(32767.0f, v));
                out = static_cast<int16_t>(v);
                if (++p.pos >= p.total) p.active = false;
            }
            frame[0] = frame[1] = out;
        }
        if (i2s.write(reinterpret_cast<uint8_t *>(stereo), sizeof(stereo)) != sizeof(stereo)) {
            vTaskDelay(1);  // timed out: do not spin the core
        }
    }
}
}  // namespace

bool audioBegin() {
    cueQueue = xQueueCreate(2, sizeof(Cue));
    if (!cueQueue) return false;
    i2s.setPins(I2sBclkPin, I2sWsPin, I2sDoutPin);
    i2s.setTimeout(20);
    if (!i2s.begin(I2S_MODE_STD, SampleRate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return false;
    return xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 2, nullptr, 0) == pdPASS;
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
