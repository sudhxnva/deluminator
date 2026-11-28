#pragma once

#include <stdint.h>

void irRxBegin();
// Returns true with a valid discovery frame's session and level.
bool irRxPoll(uint16_t &session, uint8_t &level);
// Toggles raw frame logging and returns the new state.
bool irRxToggleDiagnostics();
