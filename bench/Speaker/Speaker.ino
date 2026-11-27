#include <Arduino.h>
#include <ESP_I2S.h>
#include <math.h>

#if !defined(ARDUINO_XIAO_ESP32S3) || !ARDUINO_USB_CDC_ON_BOOT
#error "Select XIAO_ESP32S3 and enable USB CDC On Boot."
#endif

constexpr uint32_t SampleRate = 48000;
constexpr uint32_t ToneHz = 1000;
constexpr uint32_t ToneMs = 750;
constexpr int16_t PeakSample = 1638;  // 5% of full scale.
constexpr size_t CycleFrames = SampleRate / ToneHz;
constexpr size_t BlockFrames = SampleRate / 200;  // 5 ms.
constexpr uint32_t ToneFrames = SampleRate * ToneMs / 1000;
constexpr int32_t FadeFrames = SampleRate / 100;  // 10 ms.

I2SClass audio;
int16_t waveform[CycleFrames];
int16_t stereo[BlockFrames][2];
uint32_t framesRemaining = 0;
bool ready = false;

void printStatus() {
    Serial.printf("[SPEAKER] %s. Philips I2S TX, 48000 Hz, 16-bit stereo. "
                  "BCLK D2, WS D1, DOUT D0. t: tone, x: stop, ?: status.\n",
                  ready ? (framesRemaining ? "Tone active" : "Ready, sending silence")
                        : "I2S unavailable");
}

void setup() {
    Serial.begin(115200);
    for (size_t i = 0; i < CycleFrames; ++i) {
        waveform[i] = lroundf(PeakSample * sinf(2.0f * PI * i / CycleFrames));
    }

    audio.setPins(D2, D1, D0);  // BCLK, WS, DOUT to amplifier DIN.
    audio.setTimeout(20);      // Bound waits for an I2S write.
    ready = audio.begin(I2S_MODE_STD, SampleRate, I2S_DATA_BIT_WIDTH_16BIT,
                        I2S_SLOT_MODE_STEREO);
    if (!ready) {
        Serial.println("[SPEAKER] I2S initialization failed.");
    }
    printStatus();
}

void loop() {
    while (Serial.available()) {
        switch (Serial.read()) {
            case '?':
                printStatus();
                break;
            case 't':
                if (ready && framesRemaining == 0) {
                    framesRemaining = ToneFrames;
                    Serial.println("[SPEAKER] Tone started: 1000 Hz, 750 ms, 5% peak.");
                }
                break;
            case 'x':
                framesRemaining = 0;
                if (ready) {
                    Serial.println("[SPEAKER] Stop requested. Subsequent frames are silent.");
                }
                break;
        }
    }
    if (!ready) {
        delay(1);
        return;
    }

    const bool wasPlaying = framesRemaining != 0;
    for (auto &frame : stereo) {
        int16_t sample = 0;
        if (framesRemaining) {
            const uint32_t elapsed = ToneFrames - framesRemaining;
            const int32_t gain = min<uint32_t>(FadeFrames, min(elapsed, framesRemaining - 1));
            sample = static_cast<int32_t>(waveform[elapsed % CycleFrames]) * gain / FadeFrames;
            --framesRemaining;
        }
        frame[0] = frame[1] = sample;
    }

    if (audio.write(stereo, sizeof(stereo)) != sizeof(stereo)) {
        framesRemaining = 0;
        audio.end();
        ready = false;
        Serial.println("[SPEAKER] I2S write failed. Reset to retry.");
    } else if (wasPlaying && framesRemaining == 0) {
        Serial.println("[SPEAKER] Tone queued in full. Subsequent frames are silent.");
    }
}
