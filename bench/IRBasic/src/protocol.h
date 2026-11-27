#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

constexpr uint8_t ProtocolVersion = 1;
constexpr uint8_t AckType = 1;
constexpr uint8_t DiscoveryTag = 0xD7;

inline uint8_t discoveryChecksum(uint16_t session) {
    uint8_t crc = DiscoveryTag;
    for (unsigned byte = 0; byte < 2; ++byte) {
        crc ^= static_cast<uint8_t>(session >> (byte * 8));
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc << 1) ^ ((crc & 0x80) ? 0x07 : 0);
        }
    }
    return crc;
}

inline uint32_t discoveryFrame(uint16_t session) {
    return session | (uint32_t(DiscoveryTag) << 16)
           | (uint32_t(discoveryChecksum(session)) << 24);
}

inline uint16_t discoverySession(uint32_t frame) {
    const auto session = static_cast<uint16_t>(frame);
    return frame == discoveryFrame(session) ? session : 0;
}

struct Ack {
    uint8_t version;
    uint8_t type;
    uint8_t lamp;
    uint8_t sessionLow;
    uint8_t sessionHigh;
};

static_assert(sizeof(Ack) == 5, "ACK wire size changed");

inline Ack makeAck(uint8_t lamp, uint16_t session) {
    return {ProtocolVersion, AckType, lamp, static_cast<uint8_t>(session),
            static_cast<uint8_t>(session >> 8)};
}

enum class Selection : uint8_t { NoTarget = 0, TargetAcquired = 1, AmbiguousTarget = 2 };

constexpr uint32_t RemoteShotMagic = 0x444C5101;
struct RemoteRequest {
    uint32_t magic;
    uint32_t request;
};
struct RemoteResult {
    uint32_t request;
    uint16_t session;
    Selection selection;
    uint8_t lamp;
};
static_assert(sizeof(RemoteRequest) == 8 && sizeof(RemoteResult) == 8, "Remote wire size changed");

class Responses {
public:
    void begin(uint16_t session) {
        session_ = session;
        count_ = 0;
        firstLamp_ = 0;
        memset(seen_, 0, sizeof(seen_));
    }

    bool add(const Ack &ack, size_t length = sizeof(Ack)) {
        if (length != sizeof(Ack) || ack.version != ProtocolVersion ||
            ack.type != AckType || ack.lamp == 0 || session_ == 0 ||
            (ack.sessionLow | (uint16_t(ack.sessionHigh) << 8)) != session_) {
            return false;
        }
        const uint8_t bit = 1u << (ack.lamp % 8);
        auto &byte = seen_[ack.lamp / 8];
        if (byte & bit) {
            return false;
        }
        byte |= bit;
        if (count_++ == 0) {
            firstLamp_ = ack.lamp;
        }
        return true;
    }

    Selection result() const {
        if (count_ == 0) {
            return Selection::NoTarget;
        }
        return count_ == 1 ? Selection::TargetAcquired : Selection::AmbiguousTarget;
    }

    uint8_t firstLamp() const { return firstLamp_; }

private:
    uint16_t session_ = 0;
    uint8_t count_ = 0;
    uint8_t firstLamp_ = 0;
    uint8_t seen_[32] = {};
};
