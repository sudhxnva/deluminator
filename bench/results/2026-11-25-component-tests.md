# Individual component testing

November 25, 2026 · Mountain Time

- **Speaker** worked after the NS4168 supply wiring was corrected to
  3.28 V measured at the module.
- **Haptics** worked at 50% after seating the L293D and reconnecting ENA.
  Physical alternation and stop were confirmed. Start-duty testing is open.
- **Hall sensor** on D10 / GPIO9 produced digital transitions in the magnet
  test window. The operator saw the module LED light when the magnet came
  close. D10 polarity and sensor identification are open.
- **White tip LED and stack strip** compiled. Physical tests are pending.

## Target and build checks

The wand appeared at `/dev/cu.usbmodem2101` as Espressif USB JTAG/serial
(`303A:1001`). Its USB serial number and its running firmware’s station MAC
both matched the wand address in [IR findings](ir-findings.md),
`44:BD:8D:70:D8:34`. The IR dashboard was stopped, which released the port.
The 115200 baud console responded to `?` with:

```text
[WAND] Ready on GPIO7, disarmed. a arms, d sends once, t starts interval test, x stops.
```

Arduino CLI compiled each sketch with target `esp32:esp32:XIAO_ESP32S3` and
Arduino ESP32 core 3.3.11 using native USB CDC. StackStrip used Adafruit
NeoPixel 1.15.5.

| Sketch | Compile | Flash bytes | Global RAM bytes | Upload this session |
|---|---|---:|---:|---|
| [Speaker](../Speaker/Speaker.ino) | Passed | 306,637 | 23,008 | Passed, flash hash verified |
| [Haptic](../Haptic/Haptic.ino) | Passed | 280,788 | 21,992 | One-second pulse update uploaded and flash hash verified |
| [TipLED](../TipLED/TipLED.ino) | Passed | 271,941 | 21,840 | Pending |
| [StackStrip](../StackStrip/StackStrip.ino) | Passed | 298,494 | 22,360 | Pending |
| [HallEffect](../HallEffect/HallEffect.ino) | Passed | 281,841 | 22,128 | Passed, flash hash verified |

A host-side check of the speaker sketch used a stub I²S sink. It verified
zero PCM at startup and after stop, 36,000 stereo frames per completed
tone, identical left and right samples, peaks of ±1,638, and shutdown on
a simulated write failure.

## Speaker

The operator supplied photos of the XIAO breadboard and amplifier. The
wire colors trace from the XIAO pad rows to the amp’s labeled connector.
The operator confirmed that the breadboard rails are tied to VIN and GND.

| Signal | Connection | Evidence |
|---|---|---|
| DIN | XIAO D0 / GPIO1 | Yellow wire in photos |
| LRC | XIAO D1 / GPIO2 | Green wire in photos |
| BCL | XIAO D2 / GPIO3 | Blue wire in photos |
| Amp V and G | XIAO 3V3 and shared GND for playback | Photos show the original VIN and GND wiring. The operator reported moving the red lead to 3V3 before upload. |
| Speaker output | Two-pin speaker connector on the amplifier | Speaker pair visible in the photo |

The breakout resembles NULLLAB’s NS4168 module. The published schematic
wires the three I²S inputs directly to the IC and shows a divider on CTRL.
Supply from the USB-fed VIN rail is nominally 5 V. At 5.0 V, the chip's
minimum I²S input high is 3.5 V (0.7 × VDD), above the XIAO's nominal 3.3 V
logic. At a 3.3 V amp supply the minimum falls to 2.31 V. NULLLAB’s ESP32
example supplies the amp with 3.3 V. The operator confirmed both motors
were disconnected before upload. Actual voltages and the board revision
have yet to be verified. The earlier setup notes report
a 4 Ω speaker. Its marking and wattage remain unverified from the front
photo. [NULLLAB module and wiring example](https://github.com/nulllaborg/i2s_audio_amplifier_module) · [NULLLAB schematic](https://github.com/nulllaborg/i2s_audio_amplifier_module/blob/main/NS4168_SCH.pdf) · [Nsiway NS4168 datasheet, section 8](https://pdf.data.kynix.com/r/datasheets/04aba3168248e67c38dd0a24fbd44cbd.pdf)

The sketch is set up for 48 kHz Philips I²S, with 16-bit left and right slots
carrying identical samples. It streams zeros at idle. `?` reports status,
`t` queues a 750 ms, 1 kHz tone at 5% digital peak with short fades, and
`x` stops generating tone samples. At this slot width the expected BCLK is
1.536 MHz and WS is 48 kHz. These are configured values. [Espressif Arduino I²S API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2s.html)

Arduino CLI uploaded the speaker sketch to the matching wand MAC on
`/dev/cu.usbmodem2101`. Esptool verified the written flash and reset the board.
Startup and `?` both reported `Ready, sending silence` at 115200 baud. The
playback sequence produced these serial events. Times are seconds from the
start of the playback console session.

```text
 9.03 TX 't'
 9.03 RX [SPEAKER] Tone started: 1000 Hz, 750 ms, 5% peak.
 9.78 RX [SPEAKER] Tone queued in full. Subsequent frames are silent.
10.80 TX 't'
10.80 RX [SPEAKER] Tone started: 1000 Hz, 750 ms, 5% peak.
11.55 RX [SPEAKER] Tone queued in full. Subsequent frames are silent.
12.57 TX 't'
12.58 RX [SPEAKER] Tone started: 1000 Hz, 750 ms, 5% peak.
12.84 TX 'x'
12.84 RX [SPEAKER] Stop requested. Subsequent frames are silent.
13.85 TX '?'
13.86 RX [SPEAKER] Ready, sending silence. Philips I2S TX, 48000 Hz, 16-bit stereo. BCLK D2, WS D1, DOUT D0. t: tone, x: stop, ?: status.
```

On the repeat, the first two tones again finished queueing after 750 ms.
The third received `x` after about 270 ms, and `?` then reported idle.
The operator heard no audio on the repeat and observed the amplifier’s
Power LED lit. A subsequent operator multimeter reading across amplifier
V and G was **2.66 V DC**, below the NS4168’s specified 3.0 V minimum supply.
The operator later reported the Power LED had gone dark. The XIAO still
enumerated on USB with the same serial number. After correcting the wiring,
the operator measured **3.28 V DC across amplifier V and G with the harness
connected**.

With that supply, the operator **confirmed audible playback**. The same
sequence sent two full tones and stopped the third after about 280 ms.
The console reported full queuing for both complete tones, acknowledged
the stop, and reported idle on `?`. Tone count, pitch stability, clicking,
distortion, and audible silence after stop were not independently reported.
CTRL, BCLK, WS, DIN
and the speaker waveform remain unmeasured. Keep the speaker pair floating
from ground when probing the differential output.

## Haptics

The operator reported disconnecting the speaker wires. Both vibration
motors were disconnected during the Haptic upload to the verified wand.
The sketch initializes D7 / GPIO44 as enable A and D6 / GPIO43 as enable B.
The operator reported ENA to D7 and ENB to D6, IN1 and IN3 to 3.3 V,
IN2 and IN4 to GND, and both L293D supplies (pins 8 and 16) to the 5 V rail.
The operator subsequently measured **5.24 V DC at each supply pin** with
the motors idle and reported 3.3 V and 0 V on the fixed direction inputs
as wired. Motor ratings and enable levels during a pulse remain unverified.
The startup and command responses below are firmware logs.

| Command | Serial observation with motors disconnected |
|---|---|
| Startup, `?` | `[HAPTIC] Ready. Both outputs off.` Default duty 50%. |
| `a` | A for 300 ms, then both outputs off. |
| `b` | B for 300 ms, then both outputs off. |
| `p` | Logged A, B, A, B for 150, 150, 300 and 300 ms with 120 ms gaps, then both outputs off. |
| `p`, then `x` | Logged A for 150 ms, off for 120 ms, B for 150 ms, then off. Stop about 480 ms into the pattern reported both outputs off. |
| `-`, then `+` | Duty changed from 50% to 40% and back to 50% while idle. |

Keep motor loads disconnected through reset and upload because D6 also
carries boot UART TX. [TI L293D datasheet](https://www.ti.com/lit/ds/symlink/l293d.pdf)

The serial session for the loaded check was opened with both motors
unplugged and left open. It reported both outputs off after startup and
after `x`. Four `-` commands set the initial duty to 10% while idle.
After the operator reconnected both motors, `a` and `b` each logged a
300 ms pulse at 10% and then both outputs off. The final `x` also reported
both outputs off. The operator reseated loose connections and reported
feeling neither motor on a repeat at 10%. At 30% and 50%, serial again
reported both 300 ms pulses and idle after each, and the operator reported
no motion on either round. Repeatable start duty, the loaded alternating
pattern and physical stop behavior remain unverified. The next check is
voltage across each output pair during a command (A on pins 3 and 6,
B on pins 11 and 14).

With the meter probes reported across pins 3 and 6, three rounds each sent
eight 300 ms A pulses at 50% duty, about 570 ms apart. Serial confirmed each
pulse ended and `x` left both outputs off. The meter reading and physical
motion during this check are pending the operator’s report.

At the operator's request, uppercase `A` and `B` were added for one-second
meter pulses. The updated build was flashed after taking the operator's
instruction to run it as confirmation that both motors were unplugged.
The new console reported both outputs off on startup. A first run of
three and a repeat of six `A` commands at 50% duty each logged
`A for 1000 ms`, followed by both outputs off one second later. The
final `x` also reported both outputs off. On the six-pulse repeat, the
operator reported **0 V across pins 3 and 6**. A separate six-pulse run
at the same duty produced a meter reading of **1.6 V DC from pin 1 (ENA)
to board GND** during the pulses. That is consistent with the DC average
of a 3.3 V, 50% duty PWM signal reaching the driver. The meter did not
measure the waveform. On another six-pulse run at 50%, the operator
reported **5 V from pin 3 (OUT1) to board GND** during the pulses.
A separate run produced **12 mV from pin 6 (OUT2) to board GND**.
The separate readings prompted a direct repeat at the IC legs with the
motors unplugged. At 50% duty, the operator reported **4.7 V across
pins 3 and 6** during six one-second A pulses. This confirms unloaded
voltage at channel A. The earlier 0 V reading was not reproduced, and
the meter reading does not establish the voltage waveform or loaded
motor voltage. After asking the operator to reconnect only motor A, three
300 ms A pulses at 50% duty were sent, followed by repeats of three and
five pulses. The operator confirmed **motor A moved** on the five-pulse
repeat. The exact count and physical stop timing were not reported.
The console reported idle after each pulse and after `x`. After asking
the operator to reconnect motor B across pins 11 and 14, five 300 ms B
pulses at 50% duty were sent about two seconds apart. The console reported
both outputs off after each and after `x`. The operator then confirmed
**both motors worked** and reported that holding the L293D down in the
breadboard restored reliable contact. The specific loose pin was not
identified.

At 50% duty, a loaded `p` run logged A, B, A, B for 150, 150, 300 and
300 ms with 120 ms gaps, then both outputs off. A second `p` run was
stopped by `x` about 160 ms into the third pulse and reported both
outputs off. Physical pattern and stop observations are pending.
Each motor's repeatable start duty still needs to be checked after
restoring the driver contact.

After the pattern tests, the operator reported **motor A running
continuously**. An immediate `x` received `[HAPTIC] Both outputs off`.
The operator found the ENA connection had come off. After reconnection,
the operator requested a repeat. At 50%, the first `p` run logged all
four pulses and returned to idle. The second was stopped by `x` about
160 ms into its third pulse. Both runs logged both outputs off. The
operator said both repeat runs worked as expected, confirming physical
alternation and stopping after the ENA connection was restored.

For start-duty testing, two `-` commands reduced idle duty from 50% to
30%. Three separate 300 ms pulses were sent to each motor in A/B pairs.
Serial reported both outputs off after each pulse and after `x`.
The operator's count of starts at 30% is pending.

## Hall-effect sensor

The operator reported the Hall signal connected to **D10 / GPIO9** on the
breadboard. The sensor model, supply voltage and output type are pending
confirmation. The final hardware plan's D5 assignment applies to the
perfboard. Arduino CLI uploaded HallEffect to the established wand MAC.
The instruction to proceed was taken as confirmation that the motors had
been disconnected. [Seeed pin map](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#hardware-overview)

[HallEffect](../HallEffect/HallEffect.ino) boots with D10 as a high-impedance
input. At 115200 baud, `d` watches digital transitions, `u` adds the XIAO's
internal 3.3 V pull-up for a verified open-drain output without an existing
pull-up, `a` streams raw ADC readings, and `x` stops. Check that the sensor
shares ground with the XIAO and that its signal is compatible with the
3.3 V input before running the sketch. Keep the motors disconnected during
the upload.

With `d` and the pull-up disabled, the first 30-second window reported an
initial HIGH and no transitions. A second 45-second window requested by
the operator again started HIGH and logged six transitions to LOW and
five back to HIGH. It ended LOW before `x` returned the sketch to idle.
The operator was asked to bring each magnet face near and then pull it
away. On November 26, the operator confirmed the module LED lit when a
magnet approached and was unsure of the magnet position at the end of
the window. The LED response and D10 transitions were observed
independently. Active polarity, individual magnet-face response, and
repeatable return to baseline are still unverified. No D10 voltage
measurement or analog test was performed.

## Remaining component tests

The wiring below comes from [SETUP.md](../SETUP.md) and the [bench guide](../README.md).
No commands in this table have been run on hardware in this session.

| Component | Preflight and expected wiring | Commands to run | Physical result |
|---|---|---|---|
| White tip LED | D9 / GPIO8 to the anode through a verified series resistor, cathode to ground. | `o`, `x`, `b`. | Pending steady on, off and three blinks with final off. |
| Stack strip | Availability and wiring pending. The sketch expects four WS2812-compatible GRB pixels, D4 / GPIO5 through a level shifter to DIN, and common ground. Verify strip voltage, pixel count and data direction. | `r`, `g`, `b`, `x`, then `+` and `-` through full and empty, including an extra press at each limit. | Pending color order, pixel sequence and boundary behavior. |

Last verified firmware on the wand is **HallEffect**, with reporting stopped
by `x` and D10 configured as an input.
