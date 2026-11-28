#pragma once

#include <stddef.h>
#include <stdint.h>

struct RadioPacket {
    uint8_t mac[6];
    uint8_t len;
    uint8_t data[32];
};

// STA mode on RadioChannel, esp_now_init, optional RADIO_TX_POWER, rx callback into a queue.
bool radioBegin();
// Adds the peer if it is not one already.
bool radioEnsurePeer(const uint8_t mac[6]);
bool radioSend(const uint8_t mac[6], const void *data, size_t len);
bool radioBroadcast(const void *data, size_t len);
// Non-blocking pop of one received packet.
bool radioReceive(RadioPacket &out);
