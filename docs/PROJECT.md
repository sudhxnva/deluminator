# Project context

The [XIAO ESP32-S3 breadboard wand and four bench lamps](../bench/SETUP.md)
are the hardware target for all immediate firmware integration. Use the bench
GPIO map and subsystem configurations, and check each subsystem's test status
before treating it as verified. The root PlatformIO targets document the
[earlier classic ESP32 and ESP32-C3 prototype](legacy-platformio.md).
The [final perfboard proposal](../hardware/final-perfboard-plan.md) can evolve
independently of bench integration.

## Firmware boundaries

- `src/main.cpp` pulls in `bench/IRBasic/src/ir_test.cpp` for PlatformIO,
  using [include/config.h](../include/config.h). Arduino IDE builds the same
  implementation from the sketch's `src/` and uses
  [BenchConfig.h](../bench/IRBasic/BenchConfig.h).
- The shared wire format lives in
  [bench/IRBasic/src/protocol.h](../bench/IRBasic/src/protocol.h).
  [include/protocol.h](../include/protocol.h) forwards to it for host tests.
  The receiver IDs and wand station MAC must match the deployed boards.
- The dashboard and observer parse serial output and link shot evidence to the
  session. Check their host tests when changing serial messages. Wand-only
  captures show acknowledgment outcomes. Use receiver consoles and a radio-only
  probe to distinguish optical misses from lost replies.

## Integration approach

- Keep bench GPIO assignments and hardware-specific settings in one place.
  Let subsystem code own electrical details and application code request
  behavior such as vibration intensity for each motor and audio playback.
- Keep IR command handling independent of the emitter drive circuit. Preserve
  mono playback by sending the same sample in both I²S slots, as the bench
  speaker sketch already does.
- Read cap open/closed state from the single Hall sensor through the sensor
  code. Keep the raw signal polarity there once it is verified with the
  hinged cap.
- Start with simple interfaces for the bench hardware. Revisit them when
  the perfboard design is ready to integrate.

## Cap-controlled discovery

Decision recorded November 26, 2026. Opening the cap starts IR discovery
for the lamp the wand is aimed at. Closing the cap stops IR transmission
and ends any active search. Bench verification is pending for the open and
closed Hall levels on D10 / GPIO9 and for closing the cap mid-search.
[Hall sensor bench results](../bench/results/2026-11-25-component-tests.md#hall-effect-sensor)

## Findings to carry forward

| Finding | Evidence and implication |
|---|---|
| IR range and selectivity are separate | Aim for reliable commands at 7–9 ft using the existing transmitter for integration. With the 100 Ω setup, the wand selected Lamp 02 on all ten shots at each tested distance from 7 to 12 ft. The four-lamp trial at roughly 6 ft produced 19 ambiguous shots out of 24. Multi-lamp selectivity at the desired range remains open. [IR range results](../bench/results/ir-findings.md) · [Four-lamp trial](../bench/results/targeting-6ft-2026-11-25.md) |
| Lamp 02 transmit power is board-specific | Radio-only testing motivated the reduced transmit power for the existing Lamp 02. Verify the return path before reusing that setting on a replacement board. [IR findings](../bench/results/ir-findings.md) |
| Speaker playback worked on the 3V3 supply | The NS4168 played at 3.28 V measured at the module. D2 / GPIO3 is a strapping pin, and the speaker pair is a differential output. The module sets CTRL internally. [Component tests](../bench/results/2026-11-25-component-tests.md) · [Bench setup](../bench/SETUP.md) |
| Both haptic channels worked at 50% duty | With both L293D supplies on the nominal 5 V rail, physical alternation and stop worked after seating the driver and reconnecting ENA. Repeatable start duty and loaded motor voltage are open. D6 / GPIO43 carries UART TX at boot. [Component tests](../bench/results/2026-11-25-component-tests.md) |
| One Hall sensor replaces the earlier copper-contact concept | D10 / GPIO9 registered magnet transitions in the standalone test. The hinged cap's magnet supplies the input for open/closed detection. The module identification and stable polarity in both cap positions are open. [Component tests](../bench/results/2026-11-25-component-tests.md) · [Bench setup](../bench/SETUP.md) |
| LED and combined-load checks are pending | TipLED and StackStrip compiled. Their physical tests, the lamp ring check, and integrated operation with peripherals powered together are still pending. [Bench reports](../bench/results/README.md) · [Bench setup](../bench/SETUP.md) |

When adding a finding, record the date, decision or failure, conditions,
observed evidence, and any open follow-up. Update wiring in the bench setup
and workflows in the corresponding guide so this page stays short.

## Layout references

The build uses PlatformIO's project manifest and source/header structure.
Standalone bench sketches follow Arduino's folder and primary-file naming rule.
If firmware grows into multiple independently built modules, PlatformIO supports
private libraries under `lib/`. ESP-IDF's `main/` and `components/` layout
applies to native ESP-IDF projects. [PlatformIO project setup](https://docs.platformio.org/en/latest/core/userguide/project/cmd_init.html) · [Arduino sketch specification](https://docs.arduino.cc/arduino-cli/sketch-specification/) · [ESP-IDF project structure](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/build-system-v2/creating-project.html)
