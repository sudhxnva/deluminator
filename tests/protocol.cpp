#include "protocol.h"

#include <cassert>

int main() {
    for (unsigned session = 1; session <= 0xffff; ++session) {
        const auto frame = discoveryFrame(session);
        assert(discoverySession(frame) == session);
        for (unsigned bit = 0; bit < 32; ++bit) {
            assert(discoverySession(frame ^ (1u << bit)) == 0);
        }
    }
    assert(discoverySession(discoveryFrame(0)) == 0);

    Responses responses;
    responses.begin(42);
    assert(responses.result() == Selection::NoTarget);
    Ack ack = makeAck(1, 41);
    assert(!responses.add(ack));
    ack = makeAck(1, 42);
    ++ack.version;
    assert(!responses.add(ack));
    ack = makeAck(1, 42);
    ++ack.type;
    assert(!responses.add(ack));
    assert(!responses.add(makeAck(0, 42)));
    assert(!responses.add(makeAck(1, 42), sizeof(Ack) - 1));
    assert(responses.result() == Selection::NoTarget);
    assert(responses.add(makeAck(1, 42)));
    assert(!responses.add(makeAck(1, 42)));
    assert(responses.result() == Selection::TargetAcquired);
    assert(responses.firstLamp() == 1);
    assert(responses.add(makeAck(255, 42)));
    assert(responses.result() == Selection::AmbiguousTarget);
    responses.begin(43);
    assert(responses.result() == Selection::NoTarget);
    assert(!responses.add(makeAck(1, 42)));
    assert(responses.add(makeAck(1, 43)));
}
