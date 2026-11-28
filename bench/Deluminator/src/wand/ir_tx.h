#pragma once

#include <stdint.h>

void irTxBegin();
// Picks a new non-zero session and sends frame 1 immediately (blocks ~68 ms).
void attemptStart(uint32_t now);
// Sends frames 2..FrameCount every FrameIntervalMs at level 0. Returns true once, ReplyWindowMs
// after the last frame; the attempt is closed after that.
bool attemptPoll(uint32_t now);
void attemptCancel();
bool attemptOpen();
uint16_t attemptSession();
