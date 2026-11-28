#include "radio.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

#include "../Config.h"

namespace {
constexpr uint8_t BroadcastMac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
constexpr size_t RxQueueDepth = 16;
QueueHandle_t rxQueue = nullptr;

// Runs in the WiFi task: copy into the queue only.
void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int length) {
    if (!rxQueue || length <= 0 || length > static_cast<int>(sizeof(RadioPacket::data))) {
        return;
    }
    RadioPacket packet{};
    memcpy(packet.mac, info->src_addr, sizeof(packet.mac));
    packet.len = static_cast<uint8_t>(length);
    memcpy(packet.data, data, length);
    xQueueSend(rxQueue, &packet, 0);
}
}  // namespace

bool radioBegin() {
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
        Serial.printf("[ESP-NOW] Channel %u, station MAC %02X:%02X:%02X:%02X:%02X:%02X\n", RadioChannel,
                      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    } else {
        Serial.printf("[ESP-NOW] Channel %u, station MAC unavailable: %s\n", RadioChannel,
                      esp_err_to_name(macStatus));
    }
    if (!rxQueue) {
        rxQueue = xQueueCreate(RxQueueDepth, sizeof(RadioPacket));
    }
    if (!rxQueue || esp_now_register_recv_cb(onReceive) != ESP_OK) {
        Serial.println("[ESP-NOW] Could not initialize reception");
        return false;
    }
    return true;
}

bool radioEnsurePeer(const uint8_t mac[6]) {
    if (esp_now_is_peer_exist(mac)) {
        return true;
    }
    esp_now_peer_info_t peer{};
    memcpy(peer.peer_addr, mac, sizeof(peer.peer_addr));
    peer.channel = RadioChannel;
    peer.ifidx = WIFI_IF_STA;
    const esp_err_t status = esp_now_add_peer(&peer);
    if (status != ESP_OK) {
        Serial.printf("[ESP-NOW] Adding peer failed: %s\n", esp_err_to_name(status));
        return false;
    }
    return true;
}

bool radioSend(const uint8_t mac[6], const void *data, size_t len) {
    if (!radioEnsurePeer(mac)) {
        return false;
    }
    const esp_err_t status = esp_now_send(mac, static_cast<const uint8_t *>(data), len);
    if (status != ESP_OK) {
        Serial.printf("[ESP-NOW] Send failed: %s\n", esp_err_to_name(status));
        return false;
    }
    return true;
}

bool radioBroadcast(const void *data, size_t len) { return radioSend(BroadcastMac, data, len); }

bool radioReceive(RadioPacket &out) { return rxQueue && xQueueReceive(rxQueue, &out, 0) == pdTRUE; }
