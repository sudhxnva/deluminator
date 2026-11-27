#include <Arduino.h>

#if !defined(ARDUINO_XIAO_ESP32S3) || !ARDUINO_USB_CDC_ON_BOOT
#error "Select XIAO_ESP32S3 and use native USB serial. D6 and D7 drive the motor enables."
#endif

constexpr uint8_t EnableA = D7;
constexpr uint8_t EnableB = D6;
constexpr uint32_t PwmHz = 2000;
constexpr uint8_t PwmBits = 8;

enum class Motor { Off, A, B };
struct Step {
    Motor motor;
    uint16_t durationMs;
};

constexpr Step PulseA[] = {{Motor::A, 300}};
constexpr Step PulseB[] = {{Motor::B, 300}};
constexpr Step MeterPulseA[] = {{Motor::A, 1000}};
constexpr Step MeterPulseB[] = {{Motor::B, 1000}};
constexpr Step Pattern[] = {
    {Motor::A, 150}, {Motor::Off, 120}, {Motor::B, 150},
    {Motor::Off, 120}, {Motor::A, 300}, {Motor::Off, 120}, {Motor::B, 300}
};

const Step *sequence = nullptr;
size_t stepCount = 0;
size_t activeStep = 0;
uint32_t stepStarted = 0;
int dutyPercent = 50;
bool ready = false;

void drive(Motor motor) {
    const uint32_t duty = (255 * dutyPercent + 50) / 100;
    ledcWrite(EnableA, motor == Motor::A ? duty : 0);
    ledcWrite(EnableB, motor == Motor::B ? duty : 0);
}

void beginStep() {
    const Step &step = sequence[activeStep];
    const char *name = step.motor == Motor::A ? "A" : step.motor == Motor::B ? "B" : "off";
    drive(Motor::Off);
    drive(step.motor);
    stepStarted = millis();
    Serial.printf("[HAPTIC] %s for %u ms\n", name, step.durationMs);
}

void startSequence(const Step *steps, size_t count) {
    sequence = steps;
    stepCount = count;
    activeStep = 0;
    Serial.printf("[HAPTIC] Starting at %d%% duty\n", dutyPercent);
    beginStep();
}

void stopSequence() {
    drive(Motor::Off);
    sequence = nullptr;
    Serial.println("[HAPTIC] Both outputs off");
}

void setup() {
    pinMode(EnableA, OUTPUT);
    pinMode(EnableB, OUTPUT);
    digitalWrite(EnableA, LOW);
    digitalWrite(EnableB, LOW);
    Serial.begin(115200);
    ready = ledcAttach(EnableA, PwmHz, PwmBits) && ledcAttach(EnableB, PwmHz, PwmBits);
    Serial.println(ready ? "[HAPTIC] Ready. Both outputs off. Send ? for commands."
                         : "[HAPTIC] PWM initialization failed.");
}

void loop() {
    while (ready && Serial.available()) {
        const int command = Serial.read();
        if (command == '?') {
            Serial.printf("[HAPTIC] a/b: 300 ms pulse A/B, A/B: 1 s pulse A/B, "
                          "p: alternating pattern, x: stop, +/-: adjust duty while idle. "
                          "Duty %d%%.\n", dutyPercent);
        } else if (command == 'x') {
            stopSequence();
        } else if (!sequence) {
            switch (command) {
                case 'a': startSequence(PulseA, sizeof(PulseA) / sizeof(PulseA[0])); break;
                case 'b': startSequence(PulseB, sizeof(PulseB) / sizeof(PulseB[0])); break;
                case 'A': startSequence(MeterPulseA, 1); break;
                case 'B': startSequence(MeterPulseB, 1); break;
                case 'p': startSequence(Pattern, sizeof(Pattern) / sizeof(Pattern[0])); break;
                case '+':
                case '-':
                    dutyPercent = constrain(dutyPercent + (command == '+' ? 10 : -10), 10, 100);
                    Serial.printf("[HAPTIC] Duty %d%%\n", dutyPercent);
                    break;
            }
        }
    }
    if (sequence && millis() - stepStarted >= sequence[activeStep].durationMs) {
        if (++activeStep == stepCount) {
            stopSequence();
        } else {
            beginStep();
        }
    }
    delay(1);
}
