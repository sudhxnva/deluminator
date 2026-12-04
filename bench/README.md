# Deluminator bench tests

Open the `.ino` for the component in Arduino IDE, select the board and upload.
Use Espressif's Arduino ESP32 core 3.x and a 115200 baud Serial Monitor.
Send `?` to see the available commands. On the wand, use the XIAO's native
USB serial connection. Review the wiring and test status before connecting
a component. [Bench setup](SETUP.md)

For compile-only checks from the project root, run
`make bench-compile SKETCH=Speaker` or select another sketch. The default
board is `esp32:esp32:XIAO_ESP32S3`. For a generic C3 with native USB
serial, pass `FQBN=esp32:esp32:esp32c3:CDCOnBoot=cdc`.

Install **Adafruit NeoPixel 1.15.5** for StackStrip and LampRing.
See [bench results](results/README.md) for observations from prior sessions.

| Sketch | Board and wiring | What to verify |
|---|---|---|
| [IRBasic](IRBasic/IRBasic.ino) | XIAO TX on D8 (GPIO7), three C3 receivers on GPIO4, Elegoo receiver on D15 (GPIO15) | Valid IR frames, which lamps saw each shot, and the wand's selection |
| [Deluminator](Deluminator/Deluminator.ino) | Wand: XIAO ESP32-S3. Lamps: C3 SuperMini ×3 and Elegoo ESP32. See [Deluminator firmware](#deluminator-firmware) | Integrated capture, release, merge and cues |
| [Speaker](Speaker/Speaker.ino) | XIAO D0–D2 to the NS4168, shared ground, supply as verified in the setup | Short tone, return to silence |
| [HallEffect](HallEffect/HallEffect.ino) | XIAO D10 (GPIO9) to the Hall signal | Magnet transitions and repeatable polarity |
| [Haptic](Haptic/Haptic.ino) | XIAO D7 (GPIO44) to ENA, D6 (GPIO43) to ENB | Pulse each motor independently and run an alternating pattern |
| [TipLED](TipLED/TipLED.ino) | XIAO D9 (GPIO8) to the white LED through a current-limiting resistor, cathode to ground | On, off and three visible blinks |
| [StackStrip](StackStrip/StackStrip.ino) | XIAO D4 (GPIO5) to DIN through a level shifter in the bench test configuration | Add and remove pixels from the base and check color order when the strip arrives |
| [LampRing](LampRing/LampRing.ino) | ESP32-C3 SuperMini pin 0 (GPIO0) to ring DIN, USB-powered VIN/5V to ring supply, common ground | Check red, green and blue on all 12 pixels and watch each pixel light in sequence |

## Deluminator firmware

One sketch, `Deluminator/Deluminator.ino`, builds for all roles. The board picks
the role. Nothing here has been verified on hardware yet. It is compile and host
tested only. Record the board, firmware and wiring you actually used.
`make test` needs a working compiler, so on macOS accept the Xcode license
(`sudo xcodebuild -license`) or use `DEVELOPER_DIR=/Library/Developer/CommandLineTools make test`.

| Role | Board and FQBN | Notes |
|---|---|---|
| Wand | XIAO ESP32-S3, `esp32:esp32:XIAO_ESP32S3` | Wiring in [SETUP.md](SETUP.md) |
| Lamps 01–03 | ESP32-C3 SuperMini, `esp32:esp32:esp32c3:CDCOnBoot=cdc` | IR RX GPIO4, ring GPIO0 |
| Lamp 04 | Elegoo ESP32, `esp32:esp32:esp32` | IR RX GPIO15, ring GPIO23 |

Compile all three with `make deluminator-compile`. Install **Adafruit NeoPixel 1.15.5**,
**IRremote 4.7.1** and the ESP32 core 3.x.

### Setup and upload

1. Upload the wand first. Open its Serial Monitor, reset it and read the MAC from
   the `[ESP-NOW]` line. Enter it as `ControllerMac` in [Config.h](Deluminator/Config.h).
2. For each C3, set `DELUMINATOR_LAMP_ID` (1, 2 or 3) near the top of Config.h
   (or define it before the include) and upload. Label the board. Lamp 02 keeps
   `RADIO_TX_POWER 34`. The classic ESP32 is fixed at ID 4.
3. After setting `ControllerMac`, upload every lamp again: lamps always need it. Upload the
   wand again only if the wand board changed.
4. Defaults after reset: Lamp 01 red, 02 green, 03 blue, 04 amber, all lit, wand empty.

### Serial commands (115200 baud, send `?`)

| Board | Commands |
|---|---|
| Wand | `?` help, `s` status, `o` / `c` simulate cap open / closed, `g` toggle simulated give, `h` return to hardware Hall and button, `t` frame-count trial, `x` stop trial, `r` reset wand, `R` reset wand and broadcast `RESET` to all lamps |
| Lamp | `?` help, `s` status, `r` reset to defaults, `d` toggle IR diagnostics |

Simulated cap and give let you run the flow before the Hall sensor and button are
verified. `h` switches back to the hardware inputs. `r` or `R` with the cap open
starts a new opening. Use `R` to reset the demo.

### Frame-count trial

1. Place the lamps at demo spacing, powered, with the cap closed.
2. Aim at one lamp and send `t` on the wand. It is accepted only while the state machine is
   `Closed` or `Done` (after a finished transfer); `s` shows the state. The wand repeats attempts on its own, and each logs per-lamp frames heard (`f=`) and the
   result. Aim for about 10 attempts per lamp, then re-aim and repeat for each lamp.
3. Send `x` to stop. Save the Serial Monitor log under `artifacts/bench/runs/`.
4. Write a dated report in [results/](results/README.md) with spacing, tube, settings
   and the margin that separated lamps. Link the evidence.

### Regenerating clips

Convert sources with `scripts/pcm_clip.py` as described in
[assets/sounds/README.md](../assets/sounds/README.md), then recompile and upload the wand.

### Bench checklist

- [ ] Lamps: each boots with its ID, default color and `Using default state` (first-boot NVS `NOT_FOUND` line is harmless). Power-cycle after a change and confirm state persists. `r` resets.
- [ ] Wand strip: pixel colors and order, tip is pixel 4. Cap polarity: use `h`, open and close the cap and confirm `[CAP] Opened` and `Closed` match. Fix `CapOpenLevel` if inverted.
- [ ] Frame-count trial above, then record the working `FrameMargin`.
- [ ] End to end: capture, release, merge (button held, then full wand), full wand, empty wand, close the cap mid-transfer, then `R`.
- [ ] Haptics: both motors, feel of each cue, and the lowest `MinDutyPercent` that reliably starts them. Keep motor power off during upload.
- [ ] Audio: generated cues audible at `AudioPeak` (and any recorded clips at `ClipPeak`), and no USB resets or boot failures with the speaker on D2 (strapping pin).

## IR discovery

Install **IRremote 4.7.1** from Library Manager. Open `IRBasic.ino` and use the
same sketch for all five boards. Use the existing 3.3 V transmitter supply and
2N2222A driver on D8. Check and record the installed LED series resistor
before testing. The earlier baseline used 330 Ω, and the later range sweep
used 100 Ω with a 1 kΩ base resistor. Each receiver takes 3.3 V and ground
from its own board. [Bench wiring](SETUP.md) · [IR findings](results/ir-findings.md)

1. Select **XIAO_ESP32S3** and upload to the wand. Open its Serial Monitor and
   reset it to read the station MAC from the `[ESP-NOW]` startup line. Enter
   that MAC as six hexadecimal bytes in the [BenchConfig.h](IRBasic/BenchConfig.h)
   tab as `ControllerMac`.
2. For each C3, select **ESP32C3 Dev Module** or its matching C3 board profile.
   Enable **USB CDC On Boot** if it uses native USB serial. Set
   `BENCH_LAMP_ID` to 1, 2, or 3 before each upload and label the board.
   Use ID 2 for the existing Lamp 02 board to apply its previously tested
   ESP-NOW transmit-power setting.
3. Select **ESP32 Dev Module** for the Elegoo classic ESP32. Its default ID
   is 4 and its receiver input is GPIO15. Reset or send `?` on each receiver
   console to verify its ID and GPIO.
4. Begin close to one receiver with the others outside the beam. Send `ad`
   on the wand. It should send three full frames. The receiver should report
   `Valid discovery session` and the wand should report
   `TARGET_ACQUIRED: Lamp NN` for the same shot. Repeat for all four IDs.
   Send `at` for repeated shots every two seconds and `x` to stop.
5. On any receiver, send `g` for a five-second GPIO edge check, `r` to toggle
   frame diagnostics, or `p` to check ESP-NOW without an IR shot. If a
   receiver logs the session but the wand misses it, use `p` to investigate
   the acknowledgment path.

`CarrierKHz` and `IR_SEND_DUTY_CYCLE_PERCENT` in `BenchConfig.h` default
to 38 kHz and 30%. Reupload the wand after changing them and log the setting.
Changing carrier duty changes the fraction of each carrier period the LED is
on. The resistor and driver circuit determine its peak current.

### Four-lamp benchmark with one laptop USB port

Power each lamp through its ESP32's USB connector using a 5 V USB wall charger
or a powered USB hub that supplies power without a host. Use a power bank only
if it stays on at the board's current draw. Connect only the wand to the
laptop and close its Serial Monitor. Double-click [Open IR Monitor.command](../scripts/Open%20IR%20Monitor.command)
to open the dashboard. Click the intended lamp to start a five-second
countdown. The dashboard shows the replies, wand decision, totals and live
serial output. Logs are saved under `artifacts/bench/runs/`. The observer accepts an explicit `--log` path for one-off captures.

To run the same benchmark from the terminal, use the observer:

```sh
uv run --no-project --with pyserial python scripts/ir_observer.py \
    --wand-only --tx /dev/cu.usbmodem101 --delay 5 \
    --label 'all lamps powered, 1 m range, 50 cm spacing, room lights on'
```

Replace the port with the wand's current USB serial port. Enter `1` through
`4` to identify the intended lamp and fire after the countdown. Confirm each
lamp at close range before starting the distance and spacing sweeps below.
Use `s` for totals and `q` to save the final totals to the JSONL log.

Each shot records the lamp IDs that acknowledged it and the wand's final
selection. One reply from the intended lamp confirms both IR decoding and
the ESP-NOW return path. Multiple replies measure targeting overlap. A
miss means the wand received no acknowledgment and can result from a lamp
power problem, an IR miss, or a lost radio reply. Use a direct USB receiver
log and the receiver's `p` command to diagnose a persistent miss.

### Multi-lamp targeting at 6 ft and 9 ft

Power all four lamps and space them 2 ft apart. Use **Start 6 ft run** or
**Start 9 ft run** after placing the wand at the corresponding distance.
For each distance, use the aim buttons to score ten shots per lamp. The
dashboard records the following outcomes from the wand's replies:

| Outcome | ESP-NOW replies |
|---|---|
| Correct | Only the intended lamp replied |
| Incorrect | Only a different lamp replied |
| Ambiguous | Two or more lamps replied |
| Missing | The wand reported no replies |

An inconclusive shot is logged separately. Repeat it until that lamp has ten
scored shots. Each completed 40-shot run saves per-lamp counts to the JSONL log.

### Optional receiver serial logging

Connect the wand and all four receivers by USB. Close any other serial monitors
on those ports. From the project root, replace each port with the corresponding
board's port:

```sh
uv run --no-project --with pyserial python scripts/ir_observer.py \
    --tx /dev/cu.usbmodemWAND \
    --rx1 /dev/cu.usbmodemLAMP1 --rx2 /dev/cu.usbmodemLAMP2 \
    --rx3 /dev/cu.usbmodemLAMP3 --rx4 /dev/cu.usbserial-LAMP4 \
    --delay 5 --label '1 m range, 50 cm spacing, room lights on, 38 kHz, 30% duty, 330 ohms'
```

Run `n` for a ten-second quiet baseline. Use `p` to confirm the radio
link to all four lamps.

### Range and spacing trials

- Enter `1` through `4` to identify the intended lamp and fire one shot after
  the countdown. For each setup, alternate targets and collect ten shots per
  lamp. Use `s` to print totals and `q` to save the final totals to the JSONL log.
- Hold spacing and aim angle steady while varying range. Then hold range
  steady while reducing center-to-center spacing. Repeat the boundary
  conditions under different lighting or carrier duty, changing one variable
  per run. Try aiming away for a no-target check and deliberately illuminating
  two receivers for an ambiguity check.
- Use the receiver list to distinguish a clean hit, a wrong lamp, multiple
  lamps, and a miss. Compare that list with the wand's selection. For example,
  multiple IR hits with only one wand acknowledgment point to a difference
  between optical coverage and radio replies. Keep inconclusive trials out of
  the pass-rate denominator and track their count.

## Haptic motors

The tested L293D setup ties IN1 and IN3 to 3.3 V, IN2 and IN4 to ground, and
VCC1 and VCC2 to the nominal 5 V rail. Use a shared ground and verify motor
voltage and current against their ratings. [Bench setup](SETUP.md) · [TI L293D datasheet](https://www.ti.com/lit/ds/symlink/l293d.pdf)

D6 is also the ESP32-S3's boot UART TX. Keep motor power disconnected during
reset, upload, and while using the other wand sketches. Connect motor power
after the haptic sketch reports both outputs off. [Seeed XIAO ESP32-S3 pinout](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#hardware-overview)

Send `a` or `b` for a 300 ms pulse. Verify that only the selected motor
moves. Send `p` for alternating short and long pulses and `x` to stop.
`+` and `-` change PWM duty in ten-point steps while idle, starting at 50%.
Record the lowest duty that reliably starts each motor and the duty at which
the short and long pulses are easy to distinguish.

## White tip LED

Send `o` and verify the white LED stays lit. Send `x` and verify it turns
off. Send `b` and count three blinks. The sketch leaves the LED off after
the sequence.

## Stack strip

The sketch assumes the four-pixel WS2812-compatible GRB segment and D4 data
connection through a level shifter. Check the [bench setup](SETUP.md) against
the actual parts.
Confirm the strip type, actual pixel count, supply and DIN direction when it
arrives. Install **Adafruit NeoPixel 1.15.5** from Library Manager.
Use a common ground between the strip supply and the XIAO.

Send `r`, `g`, and `b` to check the actual colors. Send `x` to clear, then
`+` four times and `-` four times. Check that pixels fill in order from the
base and empty from the most recently lit pixel. Verify extra presses at
either end leave the display at that end.

## Lamp LED ring

The sketch assumes a 5 V, 12-pixel WS2812-compatible GRB ring. Install
**Adafruit NeoPixel 1.15.5** from Library Manager. With the lamp on USB,
verify that the VIN/5V pad supplies 5 V to the ring and that the lamp's
data lead goes to **DIN** with a shared ground. If the ring flickers or
stays dark with 5 V power and 3.3 V data, check the DIN connection and use
a 74AHCT125 or equivalent to shift the data signal to 5 V.
[Adafruit NeoPixel logic level guide](https://learn.adafruit.com/adafruit-neopixel-uberguide/logic-level)

Open `LampRing.ino` and select **ESP32C3 Dev Module** for a SuperMini
(pin 0 is GPIO0). For a **XIAO_ESP32C3**, the sketch uses its labeled D0
(GPIO2). Enable **USB CDC On Boot**, upload, and open Serial Monitor at
**115200 baud**. Uploading this sketch replaces the lamp's current firmware.

At startup, one dim white pixel moves around the ring, visiting all 12
positions every 3.6 seconds. Send `x` to stop and clear the ring or `c` to
restart the chase. Send `?` to confirm the configured GPIO and pixel count.
Send `r`, `g`, and `b` individually and verify that all 12 pixels show
the requested color.

## Findings to record

Use this table in a dated report under [results/](results/README.md). Add a row
for each condition and link the relevant capture or serial output.

| Component and date | Setup and settings | Expected behavior | Observed results | Decision for the wand |
|---|---|---|---|---|
| IR | Distance, spacing, aim angle, lighting, carrier, duty, resistor | Intended lamp only, matching wand selection | Attempts, target-only hits, cross-hits, misses, inconclusive trials and any wand/receiver disagreement | Reliable range and spacing under these conditions |
| Haptic | Motor A/B, supply, PWM duty, pattern | Correct motor and recognizable timing | Start threshold, perceived pattern, stop result | Duty and pattern to use |
| Tip LED | LED, resistor, D9 | Steady on, off, three blinks | Visibility and command response | Tip visibility in expected lighting |
| Strip | Part, count, supply, data pin | Correct colors, stack fills and drains | Color order and pixel sequence | Strip type, color order and count |
