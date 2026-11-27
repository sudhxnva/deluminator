#include <Arduino.h>

#if !defined(ARDUINO_XIAO_ESP32S3) || !ARDUINO_USB_CDC_ON_BOOT
#error "Select XIAO_ESP32S3 and enable USB CDC On Boot."
#endif

constexpr uint8_t HallPin = D10;
constexpr uint32_t DigitalIntervalMs = 10;
constexpr uint32_t AnalogIntervalMs = 500;

enum class Mode { Idle, Digital, Analog };
Mode mode = Mode::Idle;
int lastLevel = -1;
uint32_t lastSampleMs = 0;

void startDigital(bool pullup) {
    pinMode(HallPin, pullup ? INPUT_PULLUP : INPUT);
    mode = Mode::Digital;
    lastLevel = -1;
    Serial.println(pullup ? "[HALL] Digital watch with 3.3 V pull-up."
                          : "[HALL] Digital watch without pull-up.");
}

void printCommands() {
    Serial.println("[HALL] D10 / GPIO9. d: digital watch, u: digital with internal pull-up, "
                   "a: analog readings, x: stop, ?: commands.");
}

void setup() {
    pinMode(HallPin, INPUT);
    Serial.begin(115200);
    printCommands();
}

void loop() {
    while (Serial.available()) {
        switch (Serial.read()) {
            case '?': printCommands(); break;
            case 'd': startDigital(false); break;
            case 'u': startDigital(true); break;
            case 'a':
                pinMode(HallPin, INPUT);
                mode = Mode::Analog;
                lastSampleMs = millis() - AnalogIntervalMs;
                Serial.println("[HALL] Analog watch, raw ADC counts.");
                break;
            case 'x':
                pinMode(HallPin, INPUT);
                mode = Mode::Idle;
                Serial.println("[HALL] Idle.");
                break;
        }
    }

    const uint32_t now = millis();
    if (mode == Mode::Digital && (lastLevel < 0 || now - lastSampleMs >= DigitalIntervalMs)) {
        lastSampleMs = now;
        const int level = digitalRead(HallPin);
        if (level != lastLevel) {
            lastLevel = level;
            Serial.printf("[HALL] %lu ms D10 %s\n", static_cast<unsigned long>(now),
                          level == HIGH ? "HIGH" : "LOW");
        }
    } else if (mode == Mode::Analog && now - lastSampleMs >= AnalogIntervalMs) {
        lastSampleMs = now;
        Serial.printf("[HALL] %lu ms D10 ADC %d\n", static_cast<unsigned long>(now),
                      analogRead(HallPin));
    }
    delay(1);
}
