#include <Arduino.h>
#include <WiFi.h>
#include <esp_arduino_version.h>
#include <esp_idf_version.h>
#include <esp_now.h>
#include <esp_wifi.h>

#ifdef DELUMINATOR_PLATFORMIO_BUILD
#include "config.h"
#else
#include "../BenchConfig.h"
#endif

#define NO_LED_FEEDBACK_CODE
#ifdef DELUMINATOR
#define DISABLE_CODE_FOR_RECEIVER
#else
#define DECODE_ONKYO
#endif
#include <IRremote.hpp>

#include "protocol.h"

bool startRadio() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    const esp_err_t channelStatus = esp_wifi_set_channel(RadioChannel, WIFI_SECOND_CHAN_NONE);
    if (channelStatus != ESP_OK) {
        Serial.printf("[ESP-NOW] Channel setup failed: %s\n", esp_err_to_name(channelStatus));
        return false;
    }
    const esp_err_t initStatus = esp_now_init();
    if (initStatus != ESP_OK) {
        Serial.printf("[ESP-NOW] Init failed: %s\n", esp_err_to_name(initStatus));
        return false;
    }
#ifdef RADIO_TX_POWER
    // ESP-IDF expresses transmit power in quarter-dBm units.
    const esp_err_t powerStatus = esp_wifi_set_max_tx_power(RADIO_TX_POWER);
    if (powerStatus != ESP_OK) {
        Serial.printf("[ESP-NOW] TX power setup failed: %s\n", esp_err_to_name(powerStatus));
        return false;
    }
#endif
    // Read the radio directly because the Arduino network interface starts asynchronously.
    uint8_t mac[6] = {};
    const esp_err_t macStatus = esp_wifi_get_mac(WIFI_IF_STA, mac);
    if (macStatus == ESP_OK) {
        Serial.printf("[ESP-NOW] Channel %u, station MAC %02X:%02X:%02X:%02X:%02X:%02X\n",
                      RadioChannel, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    } else {
        Serial.printf("[ESP-NOW] Channel %u, station MAC unavailable: %s\n",
                      RadioChannel, esp_err_to_name(macStatus));
    }
    return true;
}

esp_err_t addRadioPeer(const uint8_t *mac) {
    esp_now_peer_info_t peer{};
    memcpy(peer.peer_addr, mac, sizeof(peer.peer_addr));
    peer.channel = RadioChannel;
    peer.ifidx = WIFI_IF_STA;
    return esp_now_add_peer(&peer);
}

#ifdef DELUMINATOR
namespace {
struct ReceivedAck {
    Ack packet;
    uint8_t source[6];
    uint32_t timestamp;
};

QueueHandle_t ackQueue;
Responses responses;
bool armed = false;
bool discovering = false;
bool intervalTest = false;
uint16_t session = 0;
uint32_t started = 0;
uint32_t lastFrame = 0;
unsigned framesSent = 0;
#ifndef SWAPPED_BOARDS
QueueHandle_t remoteRequests;
uint32_t remoteShot = 0;
uint32_t lastRemoteShot = 0;
#endif

#if ESP_ARDUINO_VERSION_MAJOR >= 3
void receiveAck(const esp_now_recv_info_t *info, const uint8_t *data, int length) {
    const uint8_t *source = info->src_addr;
#else
void receiveAck(const uint8_t *source, const uint8_t *data, int length) {
#endif
#ifndef SWAPPED_BOARDS
    if (remoteRequests && length == sizeof(RemoteRequest) &&
        memcmp(source, GatewayMac, sizeof(GatewayMac)) == 0) {
        RemoteRequest request{};
        memcpy(&request, data, sizeof(request));
        if (request.magic == RemoteShotMagic && request.request) {
            xQueueSend(remoteRequests, &request.request, 0);
        }
        return;
    }
#endif
    if (length != sizeof(Ack)) {
        return;
    }
    ReceivedAck received{};
    memcpy(&received.packet, data, sizeof(received.packet));
    memcpy(received.source, source, sizeof(received.source));
    received.timestamp = millis();
    xQueueSend(ackQueue, &received, 0);
}

void beginDiscovery() {
    armed = false;
    if (++session == 0) {
        ++session;
    }
    responses.begin(session);
    framesSent = 0;
    discovering = true;
    started = millis();
    Serial.printf("[IR] Starting discovery session %u at %u kHz\n", session, CarrierKHz);
}

void handleInput() {
    while (Serial.available()) {
        const int command = Serial.read();
        if (command == '?' || command == 's') {
            const char *state = intervalTest ? "interval test active"
                                : discovering ? "discovering" : (armed ? "armed" : "disarmed");
            Serial.printf("[WAND] Ready on GPIO%u, %s. a arms, d sends once, t starts interval test, x stops.\n",
                          IrTxPin, state);
        } else if (command == 'x') {
            armed = false;
            intervalTest = false;
            discovering = false;
#ifndef SWAPPED_BOARDS
            remoteShot = 0;
#endif
            Serial.println("[IR] Stopped and disarmed.");
        } else if (command == 'a' && !discovering && !intervalTest) {
            armed = true;
            Serial.println("[IR] Armed. Send d once or t for interval test.");
        } else if ((command == 'd' || command == 't') && !discovering && !intervalTest) {
            if (!armed) {
                Serial.println(command == 't' ? "[IR] Send a to arm before starting interval test."
                                             : "[IR] Disarmed. Verify the transmitter wiring before arming.");
            } else {
                intervalTest = command == 't';
                if (intervalTest) {
                    Serial.printf("[IR] Interval test started, every %lu ms. Send x to stop.\n",
                                  static_cast<unsigned long>(IntervalTestMs));
                }
                beginDiscovery();
            }
        }
    }
}

void serviceDiscovery() {
    ReceivedAck received{};
    while (xQueueReceive(ackQueue, &received, 0) == pdTRUE) {
        if (!discovering || received.timestamp - started >= AckWindowMs ||
            !responses.add(received.packet)) {
            continue;
        }
        const auto *mac = received.source;
        Serial.printf("[ESP-NOW] Lamp %02u responded from %02X:%02X:%02X:%02X:%02X:%02X\n",
                      received.packet.lamp, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
    if (!discovering) {
        return;
    }

    const uint32_t now = millis();
    if (now - started >= AckWindowMs) {
        discovering = false;
        const Selection selection = responses.result();
#ifndef SWAPPED_BOARDS
        if (remoteShot) {
            const RemoteResult report{remoteShot, session, selection,
                                      selection == Selection::TargetAcquired ? responses.firstLamp() : uint8_t{0}};
            esp_now_send(GatewayMac, reinterpret_cast<const uint8_t *>(&report), sizeof(report));
            remoteShot = 0;
        }
#endif
        switch (selection) {
            case Selection::NoTarget:
                Serial.println("[DISCOVERY] NO_TARGET");
                break;
            case Selection::TargetAcquired:
                Serial.printf("[DISCOVERY] TARGET_ACQUIRED: Lamp %02u\n", responses.firstLamp());
                break;
            case Selection::AmbiguousTarget:
                Serial.println("[DISCOVERY] AMBIGUOUS_TARGET");
                break;
        }
    } else if (framesSent < FrameCount && (framesSent == 0 || now - lastFrame >= FrameIntervalMs)) {
        lastFrame = now;
        ++framesSent;
        // Send a full NEC-timed frame on every attempt so any one frame is sufficient.
        IrSender.sendPulseDistanceWidth(CarrierKHz, NEC_HEADER_MARK, NEC_HEADER_SPACE,
                                        NEC_BIT_MARK, NEC_ONE_SPACE, NEC_BIT_MARK, NEC_ZERO_SPACE,
                                        discoveryFrame(session), NEC_BITS, PROTOCOL_IS_LSB_FIRST, 0, 0);
        Serial.printf("[IR] Sent frame %u/%u\n", framesSent, FrameCount);
    }
}
}  // namespace

void setup() {
#if !defined(DELUMINATOR_PLATFORMIO_BUILD)
    pinMode(IrTxPin, OUTPUT);
    digitalWrite(IrTxPin, LOW);
#endif
    Serial.begin(115200);
    delay(250);
    if (!startRadio()) {
        return;
    }
    ackQueue = xQueueCreate(32, sizeof(ReceivedAck));
#ifndef SWAPPED_BOARDS
    if (addRadioPeer(GatewayMac) == ESP_OK) {
        remoteRequests = xQueueCreate(4, sizeof(uint32_t));
    }
#endif
    if (!ackQueue || esp_now_register_recv_cb(receiveAck) != ESP_OK) {
        Serial.println("[ESP-NOW] Could not initialize ACK reception");
        if (ackQueue) {
            vQueueDelete(ackQueue);
            ackQueue = nullptr;
        }
        return;
    }
    session = static_cast<uint16_t>(esp_random());
    IrSender.begin(IrTxPin);
#if !defined(DELUMINATOR_PLATFORMIO_BUILD)
    Serial.printf("[IR] Carrier %u kHz, duty %u%%\n", CarrierKHz, IR_SEND_DUTY_CYCLE_PERCENT);
#endif
    Serial.printf("[WAND] Ready on GPIO%u. IR disarmed. Send ? for commands.\n", IrTxPin);
}

void loop() {
    if (ackQueue) {
        handleInput();
#ifndef SWAPPED_BOARDS
        uint32_t request;
        while (remoteRequests && xQueueReceive(remoteRequests, &request, 0) == pdTRUE) {
            if (!discovering && !intervalTest && request != lastRemoteShot) {
                remoteShot = lastRemoteShot = request;
                beginDiscovery();
            }
        }
#endif
        if (intervalTest && !discovering && millis() - started >= IntervalTestMs) {
            beginDiscovery();
        }
        serviceDiscovery();
    }
    delay(1);
}

#else
namespace {
bool ready = false;
#ifdef IR_AIM_TEST
bool diagnostics = true;
#else
bool diagnostics = false;
#endif
uint16_t lastSession = 0;
uint32_t lastSeen = 0;
QueueHandle_t sendResults;
bool probePending = false;
bool gpioProbeActive = false;
uint32_t gpioProbeStarted = 0;
volatile uint32_t gpioEdges = 0;

#if defined(IR_AIM_TEST) && AIM_LAMP_ID == 1
QueueHandle_t remoteResults;

void receiveRemoteResult(const esp_now_recv_info_t *info, const uint8_t *data, int length) {
    if (length != sizeof(RemoteResult) ||
        memcmp(info->src_addr, ControllerMac, sizeof(ControllerMac)) != 0) {
        return;
    }
    RemoteResult result{};
    memcpy(&result, data, sizeof(result));
    xQueueSend(remoteResults, &result, 0);
}

void requestRemoteShot() {
    const uint32_t id = esp_random();
    const RemoteRequest request{RemoteShotMagic, id ? id : 1};
    const esp_err_t result = esp_now_send(ControllerMac, reinterpret_cast<const uint8_t *>(&request), sizeof(request));
    if (result == ESP_OK) {
        Serial.printf("[REMOTE] Requested %lu\n", static_cast<unsigned long>(request.request));
    } else {
        Serial.printf("[REMOTE] Request failed: %s\n", esp_err_to_name(result));
    }
}
#endif

void ARDUINO_ISR_ATTR countGpioEdge() {
    gpioEdges = gpioEdges + 1;
}

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
void ackSent(const esp_now_send_info_t *, esp_now_send_status_t status) {
#else
void ackSent(const uint8_t *, esp_now_send_status_t status) {
#endif
    xQueueSend(sendResults, &status, 0);
}

void handleInput() {
    while (Serial.available()) {
        const int command = Serial.read();
#if defined(IR_AIM_TEST) && AIM_LAMP_ID == 1
        if (command == 'w' && ready && remoteResults) {
            requestRemoteShot();
            continue;
        }
#endif
        if (command == 'r') {
            diagnostics = !diagnostics;
            Serial.printf("[IR] Frame diagnostics %s\n", diagnostics ? "on" : "off");
        } else if (command == 'g' && ready && !gpioProbeActive) {
            gpioEdges = 0;
            gpioProbeStarted = millis();
            gpioProbeActive = true;
            attachInterrupt(IrRxPin, countGpioEdge, CHANGE);
            Serial.printf("[IR] Sampling GPIO%u for five seconds\n", IrRxPin);
        } else if (command == 'p' && ready && !probePending) {
            const uint8_t probe = 0;
            const esp_err_t result = esp_now_send(ControllerMac, &probe, sizeof(probe));
            probePending = result == ESP_OK;
            Serial.printf("[ESP-NOW] Radio probe: %s\n", probePending ? "queued" : esp_err_to_name(result));
        } else if (command == '?' || command == 's') {
            Serial.printf("[LAMP %02u] %s on GPIO%u. r toggles IR diagnostics, g counts edges, p probes the radio.\n",
                          LampId, ready ? "Listening" : "Radio setup failed", IrRxPin);
#if defined(IR_AIM_TEST) && AIM_LAMP_ID == 1
            if (ready && remoteResults) {
                Serial.println("[REMOTE] Gateway ready");
            }
#endif
        }
    }
}

void receiveDiscovery() {
    if (!IrReceiver.decode()) {
        return;
    }
    const auto &frame = IrReceiver.decodedIRData;
    const bool necTiming = frame.protocol == ONKYO || frame.protocol == NEC2;
    const bool completeFrame = necTiming && frame.numberOfBits == NEC_BITS && frame.rawlen == 2 * NEC_BITS + 4;
    uint16_t session = 0;
    if (completeFrame && matchMark(IrReceiver.irparams.rawbuf[frame.rawlen - 1], NEC_BIT_MARK) &&
        IrReceiver.decodeStrictPulseDistanceWidthData(NEC_BITS, 3, NEC_BIT_MARK, NEC_ONE_SPACE,
                                                      NEC_BIT_MARK, NEC_ZERO_SPACE, false)) {
        session = discoverySession(frame.decodedRawData);
    }
    if (diagnostics) {
        Serial.printf("[IR] Frame: %u pulses, %u bits, raw 0x%08lX, %s\n",
                      frame.rawlen, frame.numberOfBits, static_cast<unsigned long>(frame.decodedRawData),
                      session ? "valid discovery" : "rejected");
    }
    IrReceiver.resume();
    if (!session) {
        return;
    }

    const uint32_t now = millis();
    const bool duplicate = session == lastSession && now - lastSeen < AckWindowMs;
    lastSession = session;
    lastSeen = now;
    if (!duplicate) {
        Serial.printf("[IR] Valid discovery session %u at %lu ms\n", session, static_cast<unsigned long>(now));
    }
    // Repeated frames are retries for the same session, including when a prior ACK was lost.
    const Ack ack = makeAck(LampId, session);
    const esp_err_t result = esp_now_send(ControllerMac, reinterpret_cast<const uint8_t *>(&ack), sizeof(ack));
    if (result != ESP_OK) {
        Serial.printf("[ESP-NOW] ACK queue failed: %s\n", esp_err_to_name(result));
    } else if (!duplicate) {
        Serial.printf("[ESP-NOW] ACK queued for session %u\n", session);
    }
}
}  // namespace

void setup() {
    Serial.begin(115200);
    delay(250);
    if (!startRadio()) {
        return;
    }
#if !defined(DELUMINATOR_PLATFORMIO_BUILD)
    constexpr uint8_t unsetMac[6] = {};
    if (memcmp(ControllerMac, unsetMac, sizeof(ControllerMac)) == 0) {
        Serial.println("[ESP-NOW] Set ControllerMac in BenchConfig.h to the wand's station MAC.");
        return;
    }
#endif
    const esp_err_t result = addRadioPeer(ControllerMac);
    if (result != ESP_OK) {
        Serial.printf("[ESP-NOW] Adding wand peer failed: %s\n", esp_err_to_name(result));
        return;
    }
    sendResults = xQueueCreate(8, sizeof(esp_now_send_status_t));
    if (!sendResults || esp_now_register_send_cb(ackSent) != ESP_OK) {
        Serial.println("[ESP-NOW] Could not initialize ACK delivery diagnostics");
        return;
    }
#if defined(IR_AIM_TEST) && AIM_LAMP_ID == 1
    remoteResults = xQueueCreate(8, sizeof(RemoteResult));
    if (remoteResults && esp_now_register_recv_cb(receiveRemoteResult) != ESP_OK) {
        vQueueDelete(remoteResults);
        remoteResults = nullptr;
    }
#endif
    IrReceiver.begin(IrRxPin, DISABLE_LED_FEEDBACK);
    pinMode(IrRxPin, INPUT_PULLUP);
    ready = true;
    Serial.printf("[LAMP %02u] Listening on GPIO%u. Send ? for commands.\n", LampId, IrRxPin);
}

void loop() {
    handleInput();
    if (ready) {
#if defined(IR_AIM_TEST) && AIM_LAMP_ID == 1
        RemoteResult report{};
        while (remoteResults && xQueueReceive(remoteResults, &report, 0) == pdTRUE) {
            Serial.printf("[REMOTE] Result %lu session %u state %u lamp %u\n",
                          static_cast<unsigned long>(report.request), report.session,
                          static_cast<unsigned>(report.selection), report.lamp);
        }
#endif
        receiveDiscovery();
        if (gpioProbeActive && millis() - gpioProbeStarted >= 5000) {
            detachInterrupt(IrRxPin);
            gpioProbeActive = false;
            Serial.printf("[IR] GPIO%u: %lu edges in five seconds, current level %s\n",
                          IrRxPin, static_cast<unsigned long>(gpioEdges),
                          digitalRead(IrRxPin) ? "HIGH" : "LOW");
        }
        esp_now_send_status_t status;
        while (xQueueReceive(sendResults, &status, 0) == pdTRUE) {
            if (diagnostics || probePending || status != ESP_NOW_SEND_SUCCESS) {
                Serial.println(status == ESP_NOW_SEND_SUCCESS ? "[ESP-NOW] Wand radio acknowledged packet"
                                                              : "[ESP-NOW] Wand radio did not acknowledge packet");
            }
            probePending = false;
        }
    }
    delay(1);
}
#endif
