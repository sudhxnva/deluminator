# Earlier PlatformIO prototype

For the XIAO ESP32-S3 breadboard and four receivers, start with the
[standalone Arduino bench tests](../bench/README.md). This guide covers the earlier PlatformIO wiring and two-lamp setup. Run its commands from the project root.

The wand sends three complete NEC-timed IR discovery frames. A lamp validates the
frame and returns its ID and the session nonce to the wand over ESP-NOW. The wand
collects replies for 750 ms and reports `NO_TARGET`, `TARGET_ACQUIRED`, or
`AMBIGUOUS_TARGET`. Repeated acknowledgments from the same lamp count once.
Assign each additional lamp a different nonzero ID in `include/config.h`.

## Wiring

Power both development boards over USB. Each IR module shares ground with its
own board. IR and ESP-NOW carry the signals between the boards.

| Board | Module | Module connection | Board connection |
|---|---|---|---|
| ESP32-C3 lamp | 3.3 V-compatible IR receiver | `G` (ground) | `GND` |
| ESP32-C3 lamp | 3.3 V-compatible IR receiver | `R` (power) | `3V3` |
| ESP32-C3 lamp | 3.3 V-compatible IR receiver | `Y` (signal out) | `GPIO3` |
| ESP32 wand | IR transmitter with a driver | 3.3 V-compatible driver input | `GPIO25` |
| ESP32 wand | IR transmitter with a driver | Ground | `GND` |
| ESP32 wand | IR transmitter with a driver | Supply, if present | Confirm the module's rated supply first |

The receiver labels match [Elegoo's receiver wiring guide](https://wiki.elegoo.com/oshw-getting-started-%26-kits/irreceive-uno).
Check the part number and output level if your module differs. A receiver with
a 5 V output needs level shifting before it connects to the ESP32-C3.

The transmitter markings `S` and `−` are consistent with a
[Joy-IT KY-005](https://sensorkit.joy-it.net/en/sensors/ky-005). Verify the PCB
before applying power. Leave the unmarked middle pin open until identified.
If `S` and `−` are the bare LED anode and cathode, use a series resistor and a
low-side driver. Connect a verified supply through the resistor to `S`, connect
`−` to the driver's switched output, and connect the driver ground to the
wand's ground. `GPIO25` controls the driver input. If using a MOSFET without a
built-in input pulldown, add a 10 kΩ resistor from gate to ground to keep it off
during reset. Size the series resistor for the
LED's forward voltage and current rating. Joy-IT specifies 120 Ω at 3.3 V for
its KY-005. Keep the transmitter signal disconnected until the resistor and
driver are verified.

## Build and flash

PlatformIO uses `esp32dev` for the classic ESP32 and `esp32-c3-devkitm-1` as
a generic 4 MB ESP32-C3 build with native USB serial enabled. If the lamp board
uses a USB-to-UART bridge for serial, remove the two USB build flags from the
lamp environment in `platformio.ini`. The pin assignments, Wi-Fi channel,
carrier frequency, and timing are in `include/config.h`.

```sh
pio run
pio run -e deluminator -t upload --upload-port /dev/cu.SLAB_USBtoUART
pio run -e lamp -t upload --upload-port /dev/cu.usbmodem2101
```

Substitute your USB ports as needed. The wand's station MAC is printed at
startup. If replacing the wand, flash it first, open its serial monitor at
115200 baud, reset it, and copy the printed MAC into `ControllerMac` before
building the lamp. The current config uses `68:09:47:72:73:D0`.

On this Mac, the wand's USB bridge exposes two port names. The upload worked
through `/dev/cu.SLAB_USBtoUART`, and the serial monitor responded through
`/dev/cu.usbserial-0001`. Use one port at a time.

### Swap boards for an IR test

Flash `deluminator_c3` to the ESP32-C3 and `lamp_esp32` to the regular ESP32.
The ESP32-C3 sends IR on GPIO3. The regular ESP32 reads the receiver's `Y` pin
on GPIO25. Move the transmitter and its current-limiting circuit to the C3
and power the receiver from the regular ESP32's `3V3` and `GND`.
The lamp sends replies to the C3 station MAC `E0:72:A1:21:42:60`.

```sh
pio run -e deluminator_c3 -t upload --upload-port /dev/cu.usbmodem2101
pio run -e lamp_esp32 -t upload --upload-port /dev/cu.SLAB_USBtoUART
```

The serial commands below follow the roles. Open the C3's USB port to start
and stop the wand test.

To add a second lamp to this setup, flash `lamp_c3_02` to a spare ESP32-C3.
Connect the receiver's verified digital output to GPIO3, its ground to
`GND`, and its supply to `3V3` if the part supports 3.3 V. This lamp reports
ID 02 and replies to the existing C3 wand on channel 1. For the first test,
aim at Lamp 02 with Lamp 01 out of the beam and check for
`TARGET_ACQUIRED: Lamp 02`.

## First test

1. Open both serial monitors at 115200 baud and send `?` to see each role.
2. To test the receiver by itself, send `r` to the lamp and press a button on
   an IR remote aimed at it. Look for an `[IR] Frame` line.
3. With the transmitter circuit verified, point the wand at the receiver from
   close range. Send `a` to arm one discovery and then `d` to start it.
4. The lamp should print a valid session and `ACK queued`. The wand should
   report the corresponding lamp ID, MAC, and `TARGET_ACQUIRED`. A queued
   ACK only confirms that the lamp's radio accepted the send request.

For a repeating test with the transmitter circuit verified, send `a` and
then `t` to the wand. It sends a discovery immediately and every two seconds
afterward. Send `x` to stop and disarm. The wand starts disarmed after reset.

If the lamp sees no IR frame, check the receiver supply, GPIO3 wiring, LED
polarity, transmitter driver, and carrier. Use 38 kHz for a 38 kHz receiver
and 36 kHz for a TSOP38236. If the lamp decodes the discovery but the wand
reports `NO_TARGET`, verify the configured wand station MAC and confirm both
boards print the same Wi-Fi channel at startup.

Send `p` to the lamp to probe the radio link without an IR frame. `Wand radio
acknowledged packet` confirms delivery at the radio layer. `TARGET_ACQUIRED`
on the wand confirms that discovery completed.

If the receiver LED flashes while the lamp logs no frames, send `g` to the
lamp to count signal transitions at GPIO3 over five seconds. Check the jumper
from receiver `Y` to ESP32-C3 `GPIO3` if it reports zero edges. The lamp enables
GPIO3's internal pull-up, so an open input reads high.

## Two-receiver aiming test

Start the two-receiver dashboard from the project folder:

```sh
uv run --no-project --with pyserial python -m scripts.ir_dashboard --open
```

It finds both receivers by USB hardware ID and provides buttons for the quiet
baseline, GPIO check, radio probe and aiming trials. Keep both receivers on
USB. The regular ESP32 wand can run from a USB power bank. With the updated
`deluminator` and `lamp_test_01` firmware, the dashboard sends shots through
Lamp 01 over ESP-NOW when the wand's USB data connection is absent.

Each aiming button gives you five seconds to point the wand before the shot.
`Wireless via Lamp 01` means the dashboard can request a wireless shot. Use
`Probe radio link` to confirm the powered wand is in range. If the dashboard
gets no shot result from the wand, it records the trial as inconclusive.
The dashboard saves timestamped serial and trial logs under `artifacts/bench/runs/`.

Connect each receiver's 3.3 V-compatible output to GPIO4 and connect its
power and ground to its own C3. On this Mac the two tested receiver boards are
assigned as follows. USB port names can change after reconnecting. The monitor
checks each lamp's ID and GPIO on startup.

| Receiver | PlatformIO environment | Station MAC | USB port at setup |
|---|---|---|---|
| Lamp 01 | `lamp_test_01` | `90:70:69:AD:78:18` | `/dev/cu.usbmodem2101` |
| Lamp 02 | `lamp_test_02` | `E0:72:A1:21:42:60` | `/dev/cu.usbmodem101` |

Lamp 02's current board requires reduced Wi-Fi transmit power for reliable
radio replies. Its build sets `RADIO_TX_POWER=34` in ESP-IDF quarter-dBm units.
Radio-only testing reproduced failed replies at the default setting and
successful replies at the reduced setting.

Close Arduino Serial Monitor on the ports being observed. From the project
folder, run:

```sh
uv run --no-project --with pyserial python scripts/ir_observer.py \
    --rx1 /dev/cu.usbmodem1101 --rx2 /dev/cu.usbmodem2101
```

The monitor timestamps both consoles and saves all lines, commands and trial
results in a new `ir-test-*.jsonl` file under `artifacts/bench/runs/`. Use `n` for a ten-second quiet baseline
and `g` for a five-second GPIO edge count. The baseline counts frames and
valid discoveries while the wand is idle or disconnected.

When the wand is ready, add `--tx <wand-port>` to the command. The receiver
builds send replies to the original regular ESP32 at `68:09:47:72:73:D0`.
If a different board becomes the wand, update `ControllerMac` in
`include/config.h` and rebuild both test receiver profiles. The existing wand
firmware supports the observer's serial commands. Send `x` first if interval
mode is active, then close the wand's Serial Monitor before running the observer.

Place the receivers about 100 cm apart and aim from about six feet away.
Type `1` or `2` and press Enter while aimed at that lamp. Each command fires
one discovery session. For a solo test, add `--delay 5` to allow five seconds
to position the wand after entering the target number. Alternate targets for ten shots each, record any
changes in position or lighting, and type `s` for totals or `q` to quit.

- **Target only** means the intended receiver decoded the session. **Both**
  and **wrong only** count as cross-hits. **Miss** means neither receiver
  decoded the confirmed shot. Missing wand results or unavailable receiver
  status make a trial inconclusive.
- If a receiver missed, run `g` during an IR test. Zero edges points to the
  optical path, receiver output, power or GPIO connection. Edges with rejected
  frames point to the waveform or receiver compatibility. The log includes
  pulse count, bit count and the raw value.
- If a receiver logged a valid discovery while the wand reported
  `NO_TARGET`, use `p` to probe ESP-NOW and check the reply MAC and channel.
  The observer reports the IR outcome and the wand's result for every shot.

## Automated tests

Run `make test` from the project root.
