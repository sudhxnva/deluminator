#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "color.h"

namespace dl {

constexpr uint8_t kProtocolVersion = 2;
constexpr uint8_t kIrTag = 0xD7;
constexpr uint8_t kWandId = 0;

// IR frame: bits 0-11 session (non-zero), 12-15 level, 16-23 tag, 24-31 CRC-8 over bits 0-15.
// The CRC matches bench/IRBasic/src/protocol.h.
inline uint8_t irCrc(uint16_t payload) {
    uint8_t crc = kIrTag;
    for (unsigned byte = 0; byte < 2; ++byte) {
        crc ^= static_cast<uint8_t>(payload >> (byte * 8));
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = static_cast<uint8_t>((crc << 1) ^ ((crc & 0x80) ? 0x07 : 0));
        }
    }
    return crc;
}

inline uint32_t encodeIrFrame(uint16_t session, uint8_t level) {
    const uint16_t payload =
        static_cast<uint16_t>((session & 0x0FFF) | ((level & 0x0F) << 12));
    return payload | (uint32_t(kIrTag) << 16) | (uint32_t(irCrc(payload)) << 24);
}

inline bool decodeIrFrame(uint32_t raw, uint16_t &session, uint8_t &level) {
    const uint16_t payload = static_cast<uint16_t>(raw);
    if (static_cast<uint8_t>(raw >> 16) != kIrTag ||
        static_cast<uint8_t>(raw >> 24) != irCrc(payload) || (payload & 0x0FFF) == 0) {
        return false;
    }
    session = payload & 0x0FFF;
    level = static_cast<uint8_t>(payload >> 12);
    return true;
}

inline uint16_t nextSession(uint16_t s) {
    return (s == 0 || s >= 0x0FFF) ? 1 : static_cast<uint16_t>(s + 1);
}

enum class MsgType : uint8_t { Hello = 1, Start = 2, StartAck = 3, Reset = 4 };
enum class Action : uint8_t { None = 0, Capture = 1, Release = 2, Merge = 3 };
enum class AckResult : uint8_t { Ok = 1, Rejected = 2 };

#pragma pack(push, 1)
struct Header {
    uint8_t version;
    MsgType type;
    uint8_t lamp;
};
struct HelloMsg {
    Header h;
    uint16_t session;
    uint8_t framesHeard;
    uint8_t weakestLevel;
    uint8_t lit;
    Rgb color;
};
struct StartMsg {
    Header h;
    uint16_t txn;
    Action action;
    uint8_t expectLit;
    Rgb color;
};
struct StartAckMsg {
    Header h;
    uint16_t txn;
    AckResult result;
    uint8_t lit;
    Rgb color;
};
struct ResetMsg {
    Header h;
};
#pragma pack(pop)

static_assert(sizeof(Header) == 3, "Header wire size changed");
static_assert(sizeof(HelloMsg) == 11, "HelloMsg wire size changed");
static_assert(sizeof(StartMsg) == 10, "StartMsg wire size changed");
static_assert(sizeof(StartAckMsg) == 10, "StartAckMsg wire size changed");
static_assert(sizeof(ResetMsg) == 3, "ResetMsg wire size changed");

template <class T> constexpr MsgType msgTypeOf();
template <> constexpr MsgType msgTypeOf<HelloMsg>() { return MsgType::Hello; }
template <> constexpr MsgType msgTypeOf<StartMsg>() { return MsgType::Start; }
template <> constexpr MsgType msgTypeOf<StartAckMsg>() { return MsgType::StartAck; }
template <> constexpr MsgType msgTypeOf<ResetMsg>() { return MsgType::Reset; }

template <class T> T makeMsg(uint8_t lamp) {
    T msg;
    memset(&msg, 0, sizeof(msg));
    msg.h.version = kProtocolVersion;
    msg.h.type = msgTypeOf<T>();
    msg.h.lamp = lamp;
    return msg;
}

inline bool peekType(const uint8_t *data, size_t len, MsgType &type) {
    if (len < sizeof(Header) || data[0] != kProtocolVersion) {
        return false;
    }
    type = static_cast<MsgType>(data[1]);
    return true;
}

template <class T> bool parseMsg(const uint8_t *data, size_t len, T &out) {
    MsgType type;
    if (len != sizeof(T) || !peekType(data, len, type) || type != msgTypeOf<T>()) {
        return false;
    }
    memcpy(&out, data, sizeof(T));
    return true;
}

}  // namespace dl
