#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

#ifndef ARDUINO_XIAO_ESP32S3
#error "Select XIAO_ESP32S3 for the wand strip."
#endif

// For a four-pixel WS2812-compatible GRB strip, wired to DIN at the base.
constexpr uint8_t StripPin = D4;
constexpr uint16_t PixelCount = 4;
constexpr uint8_t TestLevel = 24;
Adafruit_NeoPixel strip(PixelCount, StripPin, NEO_GRB + NEO_KHZ800);
uint16_t depth = 0;

void showStack() {
    const uint32_t white = strip.Color(TestLevel, TestLevel, TestLevel);
    for (uint16_t pixel = 0; pixel < PixelCount; ++pixel) {
        strip.setPixelColor(pixel, pixel < depth ? white : 0);
    }
    strip.show();
    Serial.printf("[STRIP] Stack depth %u/%u\n", depth, PixelCount);
}

void showColor(uint32_t color, const char *name) {
    depth = 0;
    strip.fill(color);
    strip.show();
    Serial.printf("[STRIP] All pixels %s\n", name);
}

void setup() {
    Serial.begin(115200);
    strip.begin();
    showStack();
    Serial.println("[STRIP] Ready on D4. Send ? for commands.");
}

void loop() {
    while (Serial.available()) {
        switch (Serial.read()) {
            case '?':
                Serial.println("[STRIP] +: add, -: remove, x: clear, r/g/b: color order check.");
                break;
            case '+': if (depth < PixelCount) ++depth; showStack(); break;
            case '-': if (depth > 0) --depth; showStack(); break;
            case 'x': depth = 0; showStack(); break;
            case 'r': showColor(strip.Color(TestLevel, 0, 0), "red"); break;
            case 'g': showColor(strip.Color(0, TestLevel, 0), "green"); break;
            case 'b': showColor(strip.Color(0, 0, TestLevel), "blue"); break;
        }
    }
    delay(1);
}
