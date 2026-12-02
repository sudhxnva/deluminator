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
- The integrated interaction firmware is the single sketch
  [bench/Deluminator](../bench/Deluminator/Deluminator.ino). The board selects
  the role: XIAO ESP32-S3 is the wand, ESP32-C3 and classic ESP32 are lamps.
  Pins and timing live in [Config.h](../bench/Deluminator/Config.h). Pure logic
  (protocol, selection, stack, decision table, color mixing, debounce, lamp
  state) lives in `bench/Deluminator/src/core/` and is host-tested by
  `make test`. IRBasic stays as the IR test tool.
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

## Deluminator firmware decisions

Recorded November 27, 2026. Hardware: XIAO ESP32-S3 wand, three ESP32-C3
SuperMini lamps and one Elegoo classic ESP32 lamp. Verification for every entry
below: compile and host tests only; bench verification pending. Design:
[interaction spec](superpowers/specs/2026-11-27-deluminator-interaction-design.md).

| Decision | Reason and details |
|---|---|
| One integrated sketch in `bench/Deluminator` | One codebase for wand and lamps keeps the protocol in one place. Core logic in `src/core/` has no Arduino dependency so `make test` covers it. IRBasic remains the standalone IR test tool. |
| Tip pixel on the strip chain; white tip LED retired; optional give button on D9 | The strip has 5 pixels on D4 (0–3 side, 0 = bottom; 4 = tip), which removes a GPIO and a resistor. The button is to GND with the internal pull-up and the firmware works without it. |
| Protocol v2 | IR frame = 12-bit session, 4-bit level, tag `0xD7`, CRC-8 (same layout as IRBasic's frame). ESP-NOW messages: `HELLO`, `START`, `START_ACK`, `RESET` (broadcast). The lamp is the source of truth for lit state and color. The wand retries `START` every 40 ms for up to 15 tries (about 600 ms, so the window outlasts a lamp's NVS save before it acks) and the lamp treats the transaction ID as idempotent. |
| Wand pin map has two wirings, chosen by `DELUMINATOR_WAND_WIRING` in `Config.h` | `1` is the original bench rig. `2` (default since 2026-12-02) is the perfboard rev C, the demo wand: motor enables on D3 (front) and D4 (back) through the L293D, strip on D5, I2S BCLK / LRCLK / DOUT on D0 / D1 / D2, D6 and D7 unused because D6 is UART TX at boot. IR (D8), Hall (D10) and the give button (D9) are the same in both. Both map sets compile for the XIAO ESP32-S3. Map 2 was built with `-DDELUMINATOR_WAND_WIRING=2` and run on the rev C perfboard during bring-up on 2026-12-01/02 (Hall, IR capture and release, haptics on J3; the speaker was reported working with no log saved; logs in `artifacts/bench/runs/2026-12-0*-revC-*`). [Rev C design](../hardware/revC-l293d/README.md) |
| Perfboard wand display: 8-pixel stick plus 12-pixel ring on one chain | Rev C (wiring 2) drives the stick from D5 with the ring chained from the stick's DOUT, and 5 V/GND daisy-chained the same way. The firmware keeps 4 side slots plus the tip: each slot lights 2 stick pixels (DIN end = bottom) and all 12 ring pixels show the tip. At `StripBrightness` 40 the whole chain draws about 200 mA at full white. Wiring 1 keeps the 5-pixel strip. Compiled for both wirings on 2026-12-02; not yet run on hardware. |
| USB serial never blocks (`Serial.setTxTimeoutMs(0)`) | On a USB host that is not reading the port, each print on the S3's hardware CDC waited up to 2 s, which delayed the wand's choreography about 15 s after the lamp had already changed. Log lines are now dropped instead. Verified on the rev C wand on 2026-12-02: worst loop stall 5965 ms before, 0 after. [Result](../bench/results/2026-12-02-wand-serial-stall.md) |
| Lamp selection by frame count | A lamp is selected when it heard at least 2 more frames than the next lamp (`FrameMargin`). Ambiguous results are never guessed. The strength ladder is a stretch goal only. A lamp sends `HELLO` as soon as all 5 frames arrive, or after `HelloQuietMs` (200 ms) of silence. That bridges one missed frame (frames start 85 ms apart), so one dropout cannot cut the aimed lamp's count. The wand's reply window (`ReplyWindowMs`, 290 ms after the last frame) outlasts that wait, and static_asserts in Config.h keep the three values consistent. Replies are de-duplicated by MAC. The same lamp ID from two MACs makes the attempt ambiguous and logs `[PICK] Duplicate lamp ID`. |
| Stack model | Four side slots plus the tip, last in first out. Decision table per cap opening: lit lamp with room and no give held captures; lit lamp with the give button held or a full wand merges; dark lamp with a color releases; otherwise a no-op cue. Merge-when-full works with no button. |
| Persistence in NVS | Each lamp stores its state including the last transaction. The wand stores its stack. Serial `r` resets one board and wand `R` also broadcasts `RESET`. |
| Lamp 04 ring on GPIO23 | Moved from GPIO4 on 2026-12-02 because of space around the DIN wire. GPIO5 is a strapping pin on the classic ESP32, so it is avoided. Flashed and verified on 2026-12-02: boot log shows `ring GPIO23` and the ring lit amber after a reset. |

Behaviors to expect on the bench:

- The first boot prints an NVS `NOT_FOUND` line before `Using default state`. This is harmless.
- `r` or `R` with the cap open starts a new opening.
- Generated cues scale by `AudioPeak` and recorded clips by `ClipPeak` in [Config.h](../bench/Deluminator/Config.h).

Open items, all pending bench work:

- The frame-count trial (`t` on the wand, [procedure](../bench/README.md#deluminator-firmware)) has not been run. No selection margin is validated.
- Hall polarity: `CapOpenLevel` in Config.h is unverified. Confirm it with the hinged cap.
- `MinDutyPercent` (45) is untested. Only 50% is bench-verified.
- Strip color order, give button, lamp rings, audio with the strip powered, and the D2 strapping pin with the speaker wired have not been exercised with this firmware.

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
