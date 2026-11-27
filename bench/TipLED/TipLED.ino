#include <Arduino.h>

#ifndef ARDUINO_XIAO_ESP32S3
#error "Select XIAO_ESP32S3 for the wand's D9 LED."
#endif

constexpr uint8_t LedPin = D9;
constexpr uint32_t BlinkHalfPeriodMs = 250;
unsigned transitionsLeft = 0;
uint32_t lastTransition = 0;
bool ledOn = false;

void setLed(bool on) {
    ledOn = on;
    digitalWrite(LedPin, on ? HIGH : LOW);
    Serial.println(on ? "[TIP] On" : "[TIP] Off");
}

void setup() {
    pinMode(LedPin, OUTPUT);
    digitalWrite(LedPin, LOW);
    Serial.begin(115200);
    Serial.println("[TIP] Ready on D9. Send ? for commands.");
}

void loop() {
    while (Serial.available()) {
        switch (Serial.read()) {
            case '?': Serial.println("[TIP] o: on, x: off, b: blink three times."); break;
            case 'o': transitionsLeft = 0; setLed(true); break;
            case 'x': transitionsLeft = 0; setLed(false); break;
            case 'b':
                transitionsLeft = 5;
                setLed(true);
                lastTransition = millis();
                break;
        }
    }
    if (transitionsLeft && millis() - lastTransition >= BlinkHalfPeriodMs) {
        --transitionsLeft;
        setLed(!ledOn);
        lastTransition = millis();
    }
    delay(1);
}
