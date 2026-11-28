#pragma once

#include <stdint.h>

#include "../core/stack.h"
#include "inputs.h"

// Wand state machine: owns the light stack, discovery, the START/START_ACK transaction and the
// frame-count trial. Closed -> Searching -> (Preparing) -> AwaitAck -> Choreo -> Done -> Closed.
void flowBegin(uint32_t now);               // restore and settle the stack, seed the txn counter
void flowUpdate(CapEvent ev, uint32_t now);  // radio, cap event, state step, trial, strip; non-blocking
const dl::LightStack &flowStack();
const char *flowStateName();
bool flowTrialStart(uint32_t now);  // refused unless the state is Closed or Done
void flowTrialStop();
void flowReset(bool broadcast, uint32_t now);  // broadcast RESET first if asked, then clear locally
