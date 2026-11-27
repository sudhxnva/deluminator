#pragma once

#include <Arduino.h>

// C3s use IDs 1–3, and the classic ESP32 uses ID 4.
#ifndef BENCH_LAMP_ID
#if CONFIG_IDF_TARGET_ESP32
#define BENCH_LAMP_ID 4
#else
#define BENCH_LAMP_ID 1
#endif
#endif

// Update this station MAC if the XIAO wand board changes.
constexpr uint8_t ControllerMac[] = {0x44, 0xBD, 0x8D, 0x70, 0xD8, 0x34};
// Set this to the Lamp 01 station MAC if using the legacy wireless shot control.
constexpr uint8_t GatewayMac[] = {0x90, 0x70, 0x69, 0xAD, 0x78, 0x18};

#ifndef IR_SEND_DUTY_CYCLE_PERCENT
#define IR_SEND_DUTY_CYCLE_PERCENT 30
#endif
constexpr uint8_t CarrierKHz = 38;
constexpr uint8_t RadioChannel = 1;
constexpr unsigned FrameCount = 3;
constexpr uint32_t FrameIntervalMs = 120;
constexpr uint32_t AckWindowMs = 750;
constexpr uint32_t IntervalTestMs = 2000;

#if defined(ARDUINO_XIAO_ESP32S3)
#define DELUMINATOR
constexpr uint8_t IrTxPin = D8;
#elif CONFIG_IDF_TARGET_ESP32C3
#define IR_AIM_TEST
#define AIM_LAMP_ID BENCH_LAMP_ID
constexpr uint8_t IrRxPin = 4;
static_assert(BENCH_LAMP_ID >= 1 && BENCH_LAMP_ID <= 3, "Assign this C3 an ID from 1 to 3");
#elif CONFIG_IDF_TARGET_ESP32
#define IR_AIM_TEST
#define AIM_LAMP_ID BENCH_LAMP_ID
constexpr uint8_t IrRxPin = 15;
static_assert(BENCH_LAMP_ID == 4, "Assign the classic ESP32 ID 4");
#else
#error "Select XIAO_ESP32S3, ESP32C3 Dev Module, or ESP32 Dev Module."
#endif

#ifdef IR_AIM_TEST
constexpr uint8_t LampId = BENCH_LAMP_ID;
#if AIM_LAMP_ID == 2 && !defined(RADIO_TX_POWER)
// The existing Lamp 02 board was verified with Wi-Fi TX power of 8.5 dBm.
#define RADIO_TX_POWER 34
#endif
#endif

static_assert(CarrierKHz == 36 || CarrierKHz == 38, "Use a 36 or 38 kHz carrier");
static_assert(IR_SEND_DUTY_CYCLE_PERCENT >= 10 && IR_SEND_DUTY_CYCLE_PERCENT <= 50,
              "Use a carrier duty cycle between 10 and 50 percent");
