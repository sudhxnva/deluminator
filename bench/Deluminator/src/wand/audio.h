#pragma once

#include "cues.h"

bool audioBegin();     // I2S on D2/D1/D0, 48 kHz 16-bit stereo; starts the core-0 audio task
void audioPlay(Cue c);  // thread-safe; replaces the current cue
