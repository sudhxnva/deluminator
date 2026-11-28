#include "check.h"
#include "core/protocol.h"

#include "../../bench/IRBasic/src/protocol.h"

void test_ir_round_trip() {
    for (uint16_t s = 1; s <= 0xFFF; ++s) {
        for (uint8_t l = 0; l < 16; ++l) {
            uint16_t ds = 0;
            uint8_t dlv = 0xFF;
            CHECK(dl::decodeIrFrame(dl::encodeIrFrame(s, l), ds, dlv));
            CHECK(ds == s);
            CHECK(dlv == l);
        }
    }
}

void test_ir_rejects_bit_flips() {
    const uint16_t sessions[] = {1, 0x123, 0xFFF};
    const uint8_t levels[] = {0, 7, 15};
    for (uint16_t s : sessions) {
        for (uint8_t l : levels) {
            const uint32_t frame = dl::encodeIrFrame(s, l);
            for (unsigned bit = 0; bit < 32; ++bit) {
                uint16_t ds;
                uint8_t dlv;
                CHECK(!dl::decodeIrFrame(frame ^ (1u << bit), ds, dlv));
            }
        }
    }
}

void test_ir_rejects_session_zero() {
    uint16_t s;
    uint8_t l;
    CHECK(!dl::decodeIrFrame(dl::encodeIrFrame(0, 3), s, l));
}

void test_ir_matches_irbasic_layout() {
    const uint16_t sessions[] = {1, 0x234, 0xABC, 0xFFF};
    const uint8_t levels[] = {0, 1, 7, 15};
    for (uint16_t s : sessions) {
        for (uint8_t l : levels) {
            CHECK(dl::encodeIrFrame(s, l) == discoveryFrame(static_cast<uint16_t>(s | (l << 12))));
        }
    }
    CHECK(dl::encodeIrFrame(0x234, 0x1) == discoveryFrame(0x1234));
}

void test_next_session_wraps() {
    CHECK(dl::nextSession(0xFFF) == 1);
    CHECK(dl::nextSession(5) == 6);
}

void test_parse_checks_size_version_type() {
    dl::HelloMsg hello = dl::makeMsg<dl::HelloMsg>(2);
    uint8_t buf[sizeof(hello)];
    memcpy(buf, &hello, sizeof(hello));

    dl::HelloMsg outHello;
    dl::StartMsg outStart;
    CHECK(dl::parseMsg(buf, sizeof(buf), outHello));
    CHECK(outHello.h.lamp == 2);
    CHECK(!dl::parseMsg(buf, sizeof(buf), outStart));
    CHECK(!dl::parseMsg(buf, sizeof(buf) - 1, outHello));

    dl::MsgType type;
    CHECK(dl::peekType(buf, sizeof(buf), type));
    CHECK(type == dl::MsgType::Hello);

    buf[0] = 1;
    CHECK(!dl::parseMsg(buf, sizeof(buf), outHello));
    CHECK(!dl::peekType(buf, sizeof(buf), type));
}
