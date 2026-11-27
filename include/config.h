#pragma once

#include <stdint.h>

#ifdef SWAPPED_BOARDS
constexpr uint8_t IrTxPin = 3;
constexpr uint8_t IrRxPin = 25;
#else
constexpr uint8_t IrTxPin = 25;
#ifdef IR_AIM_TEST
constexpr uint8_t IrRxPin = 4;
#else
constexpr uint8_t IrRxPin = 3;
#endif
#endif

#if defined(SWAPPED_BOARDS) || defined(C3_LAMP_02)
constexpr uint8_t ControllerMac[] = {0xE0, 0x72, 0xA1, 0x21, 0x42, 0x60};
#else
constexpr uint8_t ControllerMac[] = {0x68, 0x09, 0x47, 0x72, 0x73, 0xD0};
#endif

#ifdef IR_AIM_TEST
constexpr uint8_t LampId = AIM_LAMP_ID;
#elif defined(C3_LAMP_02)
constexpr uint8_t LampId = 2;
#else
constexpr uint8_t LampId = 1;
#endif

constexpr uint8_t CarrierKHz = 38;
constexpr uint8_t GatewayMac[] = {0x90, 0x70, 0x69, 0xAD, 0x78, 0x18};
constexpr uint8_t RadioChannel = 1;
constexpr unsigned FrameCount = 3;
constexpr uint32_t FrameIntervalMs = 120;
constexpr uint32_t AckWindowMs = 750;
constexpr uint32_t IntervalTestMs = 2000;

static_assert(CarrierKHz == 36 || CarrierKHz == 38, "Use a 36 or 38 kHz carrier");
static_assert(LampId != 0, "Assign each lamp a unique nonzero ID");
static_assert(FrameCount > 0 && (FrameCount - 1) * FrameIntervalMs < AckWindowMs,
              "The discovery frames must fit inside the acknowledgment window");
static_assert(IntervalTestMs > AckWindowMs, "Interval tests need time to collect acknowledgments");
