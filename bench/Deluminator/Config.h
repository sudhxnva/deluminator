#pragma once

#include <Arduino.h>

#include "src/core/color.h"

// Role is chosen by board: XIAO ESP32-S3 is the wand; ESP32-C3 and classic ESP32 are lamps.
#if defined(ARDUINO_XIAO_ESP32S3)
#define DELUMINATOR_WAND
#elif CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32
#define DELUMINATOR_LAMP
#else
#error "Select XIAO_ESP32S3, ESP32C3 Dev Module, or ESP32 Dev Module."
#endif

// C3s use IDs 1-3, and the classic ESP32 uses ID 4. Set per board before uploading.
#ifdef DELUMINATOR_LAMP
#ifndef DELUMINATOR_LAMP_ID
#if CONFIG_IDF_TARGET_ESP32
#define DELUMINATOR_LAMP_ID 4
#else
#define DELUMINATOR_LAMP_ID 3
#endif
#endif
#if CONFIG_IDF_TARGET_ESP32
static_assert(DELUMINATOR_LAMP_ID == 4, "Assign the classic ESP32 ID 4");
#else
static_assert(DELUMINATOR_LAMP_ID >= 1 && DELUMINATOR_LAMP_ID <= 3, "Assign this C3 an ID from 1 to 3");
#endif
#if DELUMINATOR_LAMP_ID == 2 && !defined(RADIO_TX_POWER)
// The existing Lamp 02 board was verified with Wi-Fi TX power of 8.5 dBm.
#define RADIO_TX_POWER 34
#endif
#endif

// Update this station MAC if the XIAO wand board changes.
constexpr uint8_t ControllerMac[] = {0x44, 0xBD, 0x8D, 0x70, 0xD8, 0x34};
constexpr uint8_t RadioChannel = 1;

// IR (NEC timing, 38 kHz, 30% duty)
#ifndef IR_SEND_DUTY_CYCLE_PERCENT
#define IR_SEND_DUTY_CYCLE_PERCENT 30
#endif
constexpr uint8_t CarrierKHz = 38;

// Wand wiring: 1 = the tested bench rig (bench/SETUP.md), 2 = the perfboard rev C
// (hardware/revC-l293d). Defaults to the perfboard, which is the demo wand. Pass
// -DDELUMINATOR_WAND_WIRING=1 (or change this) to upload to the old bench rig.
#ifndef DELUMINATOR_WAND_WIRING
#define DELUMINATOR_WAND_WIRING 2
#endif
static_assert(DELUMINATOR_WAND_WIRING == 1 || DELUMINATOR_WAND_WIRING == 2,
              "DELUMINATOR_WAND_WIRING must be 1 (bench rig) or 2 (perfboard rev C)");

// Pins
#ifdef DELUMINATOR_WAND
#if DELUMINATOR_WAND_WIRING == 1
constexpr uint8_t StripPin = D4;        // 5 pixels: 0-3 side (0 = bottom), 4 = tip
constexpr uint8_t FrontMotorPin = D7;   // haptics ENA
constexpr uint8_t BackMotorPin = D6;    // haptics ENB
constexpr uint8_t I2sBclkPin = D2;
constexpr uint8_t I2sWsPin = D1;
constexpr uint8_t I2sDoutPin = D0;
#else
// Perfboard rev C. D6/D7 stay unused: D6 is UART0 TX and toggles during boot.
constexpr uint8_t StripPin = D5;        // via the 74AHCT125 (U3)
constexpr uint8_t FrontMotorPin = D3;   // L293D EN1,2 (J2)
constexpr uint8_t BackMotorPin = D4;    // L293D EN3,4 (J3)
constexpr uint8_t I2sBclkPin = D0;      // via U3
constexpr uint8_t I2sWsPin = D1;
constexpr uint8_t I2sDoutPin = D2;
#endif
// One WS2812 chain: the stack pixels (0 = bottom) then the tip pixels. The display
// has 4 side slots plus the tip; each slot spans StackPixels / 4 pixels and every
// tip pixel shows the tip.
#if DELUMINATOR_WAND_WIRING == 1
constexpr uint8_t StackPixels = 4;      // 5-pixel strip, tip is pixel 4
constexpr uint8_t TipPixels = 1;
#else
constexpr uint8_t StackPixels = 8;      // 8-pixel stick, DIN at the handle end
constexpr uint8_t TipPixels = 12;       // 12-pixel ring chained from the stick's DOUT
#endif
constexpr uint8_t StripPixels = StackPixels + TipPixels;
static_assert(StackPixels % 4 == 0 && StackPixels > 0, "StackPixels must be a multiple of the 4 side slots");
constexpr uint8_t IrTxPin = D8;
constexpr uint8_t HallPin = D10;
constexpr uint8_t GiveButtonPin = D9;   // to GND, internal pull-up
constexpr int16_t AudioPeak = 3000;  // generated cue peak amplitude (of 32767)
constexpr int16_t ClipPeak = 16000;  // peak for a full-scale recorded clip (of 32767)
#endif
#ifdef DELUMINATOR_LAMP
constexpr uint8_t RingPixels = 12;      // WS2812, GRB
#if CONFIG_IDF_TARGET_ESP32
constexpr uint8_t IrRxPin = 15;
constexpr uint8_t RingPin = 23;       // moved from GPIO4 on 2026-12-02 (space around the DIN wire)
#else
constexpr uint8_t IrRxPin = 4;
constexpr uint8_t RingPin = 0;
#endif
#endif

// Timing
constexpr uint8_t FrameCount = 5;
constexpr uint32_t FrameIntervalMs = 85;  // start to start; one NEC frame takes about 68 ms
// A lamp sends HELLO once all FrameCount frames arrive, or after HelloQuietMs with no frame.
// The quiet time must bridge one missed frame (a gap of two intervals) plus loop jitter.
constexpr uint32_t HelloQuietMs = 200;
// The wand's reply window, from the end of the last frame. Worst case is a lamp that missed an
// earlier frame, heard the last one, and then waits HelloQuietMs before its HELLO goes out.
constexpr uint32_t ReplyWindowMs = 290;
constexpr uint32_t HelloQuietJitterMs = 20;  // minimum slack over a one-frame gap
constexpr uint32_t HelloRadioMarginMs = 80;  // minimum slack for the HELLO to reach the wand
constexpr uint8_t FrameMargin = 2;
constexpr uint32_t AckTimeoutMs = 40;
constexpr uint8_t ResetCopies = 3;      // RESET broadcast repeats (no MAC ack for broadcast)
constexpr uint32_t ResetGapMs = 20;
// 50 x 40 ms = 2 s before Fizzle. An ACK normally takes ~7 ms; the slack absorbs a slow lamp NVS
// save (the lamp saves before it acks) instead of fizzling on a transfer the lamp applied.
constexpr uint8_t MaxStartTries = 50;
// After Fizzle the wand keeps resending the unconfirmed START over the radio until the lamp
// answers (it repeats its cached ACK) or this limit passes; no new transfer starts meanwhile.
constexpr uint32_t PendingResendMs = 250;
constexpr uint32_t PendingLimitMs = 10000;
constexpr uint32_t DebounceMs = 50;  // give button
// The cap hinge can wobble, so the Hall reading must hold longer before an open or close counts.
// The tip glow follows the raw reading at once (fading in), so this delay is not felt.
constexpr uint32_t CapOpenHoldMs = 150;
constexpr uint32_t CapCloseHoldMs = 100;
constexpr uint32_t TipGlowFadeMs = 300;  // dim white tip glow fade in / out
constexpr uint32_t CueRepeatMs = 2000;
constexpr uint32_t CueCooldownMs = 400;  // no blocking IR burst while a no-op cue plays
constexpr uint32_t LampFadeMs = 600;
constexpr uint32_t FlightGapMs = 200;
constexpr uint32_t TipFadeMs = 400;
constexpr uint32_t GiveDelayMs = TipFadeMs + FlightGapMs;
constexpr uint32_t MoveStepMs = 120;

// Brightness and wand hardware
constexpr uint8_t StripBrightness = 40;
constexpr uint8_t RingBrightness = 60;
constexpr uint8_t MinDutyPercent = 45;  // motor start threshold; 50% is the only bench-verified duty
constexpr uint8_t MaxDutyPercent = 90;
constexpr uint8_t CapOpenLevel = HIGH;  // unverified: confirm Hall polarity on the bench

// Default colors indexed by lamp ID (index 0 unused).
constexpr dl::Rgb DefaultColors[] = {
    {0, 0, 0},      // wand
    {255, 0, 0},    // Lamp 01 red
    {0, 255, 0},    // Lamp 02 green
    {0, 0, 255},    // Lamp 03 blue
    {255, 120, 0},  // Lamp 04 amber
};

static_assert(CarrierKHz == 36 || CarrierKHz == 38, "Use a 36 or 38 kHz carrier");
static_assert(IR_SEND_DUTY_CYCLE_PERCENT >= 10 && IR_SEND_DUTY_CYCLE_PERCENT <= 50,
              "Use a carrier duty cycle between 10 and 50 percent");
static_assert(HelloQuietMs >= 2 * FrameIntervalMs + HelloQuietJitterMs,
              "HelloQuietMs must bridge one missed IR frame");
static_assert(ReplyWindowMs >= HelloQuietMs + HelloRadioMarginMs,
              "ReplyWindowMs must outlast a lamp's quiet time plus the HELLO round trip");
