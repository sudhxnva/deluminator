#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

#if defined(ARDUINO_XIAO_ESP32C3)
constexpr uint8_t RingPin = D0;
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
constexpr uint8_t RingPin = 0;  // Pin 0 on the ESP32-C3 SuperMini.
#else
#error "Select ESP32C3 Dev Module for the SuperMini or XIAO_ESP32C3 for the XIAO."
#endif

constexpr uint16_t PixelCount = 12;
constexpr uint8_t TestLevel = 16;
constexpr uint32_t StepMs = 300;
Adafruit_NeoPixel ring(PixelCount, RingPin, NEO_GRB + NEO_KHZ800);

bool chasing = false;
uint16_t chasePixel = 0;
uint32_t lastStep = 0;

void showColor(uint32_t color, const char *name) {
    chasing = false;
    ring.fill(color);
    ring.show();
    Serial.printf("[RING] All pixels %s\n", name);
}

void showChasePixel() {
    ring.clear();
    ring.setPixelColor(chasePixel, ring.Color(TestLevel, TestLevel, TestLevel));
    ring.show();
    Serial.printf("[RING] Pixel %u/%u\n", chasePixel + 1, PixelCount);
    lastStep = millis();
}

void startChase() {
    chasing = true;
    chasePixel = 0;
    showChasePixel();
}

void setup() {
    Serial.begin(115200);
    ring.begin();
    Serial.printf("[RING] Ready on GPIO%u. Send ? for commands.\n", RingPin);
    startChase();
}

void loop() {
    while (Serial.available()) {
        switch (Serial.read()) {
            case '?':
                Serial.printf("[RING] GPIO%u, %u pixels. ", RingPin, PixelCount);
                Serial.println("r/g/b: color check, c: continuous chase, x: stop and clear.");
                break;
            case 'r': showColor(ring.Color(TestLevel, 0, 0), "red"); break;
            case 'g': showColor(ring.Color(0, TestLevel, 0), "green"); break;
            case 'b': showColor(ring.Color(0, 0, TestLevel), "blue"); break;
            case 'c': startChase(); break;
            case 'x': showColor(0, "off"); break;
        }
    }

    if (chasing && millis() - lastStep >= StepMs) {
        chasePixel = (chasePixel + 1) % PixelCount;
        showChasePixel();
    }
    delay(1);
}
