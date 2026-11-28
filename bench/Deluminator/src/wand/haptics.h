#pragma once

#include <stdint.h>

enum class HapticPattern : uint8_t { CaptureSweep, ReleaseSweep, Ambiguous, Empty, Fizzle };

bool hapticsBegin();  // attach both motor enables at 2 kHz / 8-bit, both off
// Starts a pattern, replacing any running one. durationMs only matters for the sweeps.
void hapticsPlay(HapticPattern p, uint32_t durationMs, uint32_t now);
void hapticsUpdate(uint32_t now);  // non-blocking; call every loop
void hapticsStop();                // both motors off, pattern dropped
