#pragma once

#include <stdint.h>

#include "../core/color.h"

// Colors are full scale; RingBrightness is applied at output.
void ringBegin();
void ringShow(dl::Rgb c);
void ringFade(dl::Rgb from, dl::Rgb to, uint32_t delayMs, uint32_t durationMs, uint32_t now);
void ringUpdate(uint32_t now);
bool ringBusy();
