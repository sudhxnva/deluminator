#pragma once

#include <stdint.h>

#include "../core/color.h"
#include "../core/glow.h"
#include "../core/stack.h"

// Pixel map: side slot i = pixel i (0 = bottom, nearest DIN), tip = pixel 4.
// Colors are full scale; StripBrightness is applied at output.
void stripBegin();
void stripShowStack(const dl::LightStack &s);  // static render, now
// Dim white tip glow while the tip is unlit: Steady when the cap is physically open but not yet
// confirmed, Breathe while searching. Every change fades (TipGlowFadeMs).
void stripTipGlow(dl::GlowMode mode);
void stripTipFade(dl::Rgb from, dl::Rgb to, uint32_t delayMs, uint32_t durationMs, uint32_t now);
void stripMoveDown(dl::Rgb c, uint8_t toSlot, uint32_t now);   // pixel 4 -> toSlot
void stripMoveUp(dl::Rgb c, uint8_t fromSlot, uint32_t now);   // fromSlot -> pixel 4
void stripUpdate(uint32_t now, const dl::LightStack &s);       // stack + active animation overlay
void stripCancel();  // drop any fade/move; next update redraws from the stack
bool stripBusy();

// Ownership: a new fade or move replaces any active fade or move (both touch the tip pixel).
