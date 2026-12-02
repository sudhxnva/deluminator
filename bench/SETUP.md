# Deluminator breadboard setup

Recorded November 25, 2026, with later observations from the
[component test report](results/2026-11-25-component-tests.md). Use this setup
for firmware integration. Refer to the hardware notes for the perfboard
proposal and older drawings. [Hardware notes](../hardware/README.md)

## Wand controller and power

- Seeed Studio **XIAO ESP32-S3** with its external 2.4 GHz antenna attached.
- USB powers the controller during bench work and provides its serial console
  at 115200 baud. The XIAO’s 5 V pin is USB VBUS in this setup.
- XIAO pin labels such as `D0` differ from raw ESP32-S3 GPIO numbers. See the
  [XIAO pinout and strapping-pin notes](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#hardware-overview).

## Speaker and NS4168 amplifier

The bench test used the NS4168 I²S amplifier on the labeled XIAO pads D0, D1,
and D2. Playback worked after the supply was moved to 3V3, with 3.28 V
measured across the module during the test session. The module exposes five
input connections. An internal voltage divider sets CTRL, so the XIAO uses
only the three I²S signal GPIOs for audio.

| Amplifier input | Bench connection | XIAO GPIO or supply detail |
|---|---|---|
| DIN / SDATA | `D0` | GPIO1 |
| LRC / LRCLK / WS | `D1` | GPIO2 |
| BCL / BCLK | `D2` | GPIO3 |
| V / VCC | XIAO 3V3 | 3.28 V measured at the module |
| GND | XIAO GND | Common ground |

- The operator identifies the speaker as **4 Ω, 3 W**. The earlier bench
  photo left the wattage marking unverified. Connect one speaker lead to
  each of **SPK+** and **SPK−**. [Component test report](results/2026-11-25-component-tests.md)
- The speaker sketch uses 48 kHz Philips I²S with 16-bit slots and duplicates
  mono samples in both slots for either internally selected channel.
  [Speaker sketch](Speaker/Speaker.ino)
- `D2` is GPIO3, a strapping pin for JTAG selection. Check whether the amp
  breakout biases BCLK during reset if USB or boot behavior changes.
  [Seeed XIAO ESP32-S3 guide](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#strapping-pins)
- The NS4168 IC datasheet gives a minimum input high of `0.7 × VDD` on
  BCLK, LRCLK, and SDATA. At 5 V that is 3.5 V, above the XIAO's nominal
  3.3 V signal. The direct I²S connections were tested with the amplifier
  on the 3V3 rail.
- Keep both speaker leads on the amplifier’s speaker terminals. The output
  is differential. Use a differential probe or two ground-referenced
  channels and subtraction if measuring across the speaker. Keep scope ground
  on circuit ground. Start audio tests at low digital amplitude.
  [Nsiway NS4168 datasheet, sections 8 and 10](https://pdf.data.kynix.com/r/datasheets/04aba3168248e67c38dd0a24fbd44cbd.pdf)

## Other wand components

| Component | Current connection or status |
|---|---|
| IR transmitter | XIAO `D8` / GPIO7 drives a 2N2222A low-side stage. The latest range sweep used a generic IR LED on 3.3 V with a **100 Ω LED series resistor** and a **1 kΩ base resistor**. The earlier baseline used 330 Ω in series with the LED. |
| L293D haptic driver | `D7` / GPIO44 → ENA, `D6` / GPIO43 → ENB, with independent PWM for the two coin motors at separate positions in the wand. VCC1 (pin 16) and VCC2 (pin 8) are both on the nominal 5 V rail with a common ground. IN1 and IN3 are tied to 3.3 V and IN2 and IN4 to ground for fixed direction. |
| White tip LED | Retired. The tip is now pixel 4 of the stack strip. [TipLED](TipLED/TipLED.ino) remains as an old bench sketch. |
| Stack LED strip | Five WS2812-compatible GRB pixels cut from the same strip, data on `D4` / GPIO5 through a level shifter. Pixel 0 is the bottom, nearest DIN, and pixel 4 is the tip at the top of the wand. The physical strip, supply, and DIN direction are still to be verified. [StackStrip](StackStrip/StackStrip.ino) |
| Give button | Optional momentary button on `D9` / GPIO8 to GND, using the internal pull-up. The firmware works without it. |
| Hall-effect sensor | One Hall sensor on `D10` / GPIO9 reads the magnet inside the hinged cap. It is the sole cap sensor and supersedes the earlier copper-contact proposal. The standalone test logged magnet transitions. Sensor model, supply, output type, and stable open/closed polarity are still to be verified. |

Both L293D supplies measured 5.24 V with the motors idle. Both motors moved
at 50% duty after the driver was reseated and ENA reconnected. The driver's
output voltage drop reduces the voltage available to the motors. Loaded
motor voltage, motor ratings, and repeatable start duty are still open.
The reported 4.7 V across channel A was measured with the motor unplugged.
[Component test report](results/2026-11-25-component-tests.md)

D6 is also UART0 TX during boot. Keep motor power disconnected during resets
and uploads. For the motor test, connect it after the haptic sketch reports
both enable outputs off. Use native USB for serial logs.
[Seeed pin map](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#hardware-overview) ·
[TI L293D datasheet](https://www.ti.com/lit/ds/symlink/l293d.pdf)

## IR lamp reference

The IR receivers take 3.3 V and ground from their own boards. In wand-only
tests, the lamps can use USB wall power while the wand stays on the laptop.

| Lamp | Board | Receiver signal |
|---|---|---|
| 01 | ESP32-C3 SuperMini | GPIO4 |
| 02 | ESP32-C3 SuperMini | GPIO4 |
| 03 | ESP32-C3 SuperMini | GPIO4 |
| 04 | Elegoo ESP32 DevKit | D15 / GPIO15 |

The lamp-side LED sketch expects 12 WS2812-compatible GRB pixels, with
DIN on GPIO0 for the C3 SuperMini or D0 / GPIO2 for a XIAO ESP32-C3.
The Deluminator lamp firmware puts Lamp 04's ring data on GPIO23 (moved from
GPIO4 on 2026-12-02 to make room for the DIN wire). GPIO5 is avoided because it
is a strapping pin.
[LampRing sketch](LampRing/LampRing.ino)

The wand uses [IRBasic](IRBasic/IRBasic.ino) for IR tests. The measured range
runs and radio comparisons are in [IR findings](results/ir-findings.md). The approximately
6 ft multi-lamp run has its own [report](results/targeting-6ft-2026-11-25.md) and
[shot export](results/targeting-6ft-2026-11-25.json).
