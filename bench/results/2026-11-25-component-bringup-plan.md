# Original wand component bring-up plan

Historical plan. See the [component results](2026-11-25-component-tests.md) for work since this plan was written and the [current setup](../SETUP.md) for wiring.

Continue bench testing the Deluminator wand in this workspace. Read
[SETUP.md](../SETUP.md) first and use the current XIAO ESP32-S3 breadboard wiring.
Use [the bench guide](../README.md) for the existing sketches and
[IR findings](ir-findings.md) for completed results.

## Goal

Bring up and test the speaker, haptic motors, and white tip LED as independent
Arduino sketches. Test the stack strip if it is available and wired. Record
what actually happened for each test. The IR baseline is already recorded in
the findings and the [multi-lamp report](targeting-6ft-2026-11-25.md).

## Start with the speaker

1. Verify that the reported pins 0, 1, and 2 are the XIAO’s `D0`, `D1`,
   and `D2` pads. The reported wiring is NS4168 DIN → D0, LRC → D1,
   BCL → D2, V → XIAO USB 5 V, and GND → GND. Confirm the 4 Ω speaker
   marking and its power rating. Verify that the breakout can accept the
   XIAO’s 3.3 V I²S levels at its supply voltage. See the threshold and
   differential speaker output notes in [SETUP.md](../SETUP.md).
2. Add `bench/Speaker/Speaker.ino` as a standalone Arduino IDE sketch using
   the ESP32 Arduino core 3.x I²S API. Use standard Philips I²S transmit,
   starting with 48 kHz, 16-bit stereo slots, and the same sample on both
   channels so either selected channel gets the tone. The XIAO’s DOUT goes
   to the amp’s DIN. Once pad labels are confirmed, use
   `setPins(D2, D1, D0)` in BCLK, WS, DOUT order.
   [Espressif Arduino I²S API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2s.html)
3. Start silent, print status at 115200 baud, and add serial commands for a
   short low-amplitude tone and stop. Use generated PCM so the test needs
   only the ESP32 core. Compile for `XIAO_ESP32S3`. Once wiring and the USB
   target are verified, flash the wand and verify serial startup, audible
   output, stable playback, and return to silence. Ask the operator to
   confirm audible output and any clicking or distortion.
4. If audio is missing, check I²S initialization, BCLK and LRCLK at the
   breakout, DIN transitions, the amp’s supply and logic levels, and its
   CTRL or channel straps. Record which checks were observed or measured.

## Then test the existing sketches

| Component | Sketch and test |
|---|---|
| Haptics | [Haptic](../Haptic/Haptic.ino). After verifying the L293D supplies and safe boot behavior, run `a` and `b` for individual pulses, `p` for alternating pulses, and `x` to stop. Use `+` and `-` while idle to find each motor’s repeatable start duty. Record which motor moved and whether each command stopped as expected. |
| White tip LED | [TipLED](../TipLED/TipLED.ino). Verify D9 wiring, polarity, and the series resistor. Run `o` for steady on, `x` for off, and `b` for three blinks. Record the observed output. |
| Stack strip | [StackStrip](../StackStrip/StackStrip.ino). If the part is ready, verify its voltage, data direction, color order, pixel count and level shifting before using the sketch. Run `r`, `g`, and `b` to check color order. Use `x`, `+`, and `-` to verify clearing, filling, draining, and behavior at empty and full. |

Run one component at a time with the other powered loads isolated as needed.
Close the IR dashboard or any serial monitor holding the wand’s USB port
before uploading. The wand can hold only one component test at a time.
Record which sketch is on the wand when handing it back.

## Deliverables

- The standalone speaker sketch and its compile and upload status.
- A dated Markdown test record with wiring used, commands, observed behavior,
  any measurements or serial logs, and open items. Distinguish software build
  checks from physical observations. Record unavailable modules as pending.
