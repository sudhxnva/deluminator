#pragma once

#include <stdint.h>

// One entry point for wand feedback. In this phase playCue only logs; sound and haptics attach inside it.
enum class Cue : uint8_t { CaptureWhoosh, ReleaseWhoosh, Ambiguous, Empty, Fizzle };

void playCue(Cue c);  // defined in wand_main.cpp
