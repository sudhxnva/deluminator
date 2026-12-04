#pragma once

#include <stdint.h>

enum class CapEvent : uint8_t { None, Opened, Closed };

void inputsBegin();
CapEvent inputsPollCap(uint32_t now);  // debounced Hall (CapOpenLevel), or simulated
bool inputsCapOpen();
bool inputsCapRaw();                   // undebounced Hall (or simulated), for the tip glow only
bool inputsGiveHeld();                 // D9 low (pull-up), or simulated
void inputsSimulateCap(bool open);     // switches cap source to simulation
void inputsSimulateGive(bool held);    // switches give source to simulation
void inputsUseHardware();              // back to Hall + button
bool inputsGiveSimulated();
bool inputsCapSimulated();
