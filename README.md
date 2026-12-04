# The Deluminator

**Bringing a piece of the wizarding world to life.** Sudhanva & Zhiman, ATLS 4519/5519
Inventing Interactive Systems (Fall 2026).

The Deluminator is a handheld wand that lets you **absorb, carry and release light**
around a room. Point it at a lit lamp and open the cap: the lamp fades out while the
wand glows with its color, buzzes and plays a whoosh. Walk to a dark lamp, aim and
open the cap again, and the light flows back out into it. The wand holds several
lights at once (last in, first out), and pushing a color into a lamp that is already
lit mixes the two, so red and blue make purple.

There are no screens or menus. You aim the wand, and the system responds with light,
vibration and sound.

## Demo video

▶️ **[Watch the demo on YouTube](https://youtu.be/A2rmiJ2nf2Q)**

## Photos

The photos follow the build in order, from breadboard prototype to the finished wand and lamps.
All images are in [`docs/photos/`](docs/photos/).

### 1. Breadboard proof of concept
The first working circuit: IR discovery, ESP-NOW replies and the LED feedback all on a breadboard.

<p>
<img src="docs/photos/01-breadboard-1.jpg" width="32%">
<img src="docs/photos/01-breadboard-2.jpg" width="32%">
<img src="docs/photos/01-breadboard-3.jpg" width="32%">
</p>

### 2. Laying out the protoboard
After designing the circuit, we tested the component layout on protoboard before soldering.

<p>
<img src="docs/photos/02-protoboard-layout-1.jpg" width="48%">
<img src="docs/photos/02-protoboard-layout-2.jpg" width="48%">
</p>

### 3. 3D-printed enclosures

<p>
<img src="docs/photos/03-enclosure-1.jpg" width="48%">
<img src="docs/photos/03-enclosure-2.jpg" width="48%">
</p>

### 4. Wiring the lamps

<p><img src="docs/photos/04-lamp-circuit.jpg" width="60%"></p>

### 5. Soldered wand board
All components soldered onto the protoboard (rev C: XIAO ESP32-S3, L293D motor driver, I²S amp, level shifter, IR emitter, Hall sensor).

<p>
<img src="docs/photos/05-soldered-1.jpg" width="32%">
<img src="docs/photos/05-soldered-2.jpg" width="32%">
<img src="docs/photos/05-soldered-3.jpg" width="32%">
</p>

### 6. Board bring-up
Bringing up the board one subsystem at a time after continuity and power checks.

<p>
<img src="docs/photos/06-bringup-1.jpg" width="48%">
<img src="docs/photos/06-bringup-2.jpg" width="48%">
</p>

### 7. Final assembly

<p>
<img src="docs/photos/07-assembly-1.jpg" width="32%">
<img src="docs/photos/07-assembly-2.jpg" width="32%">
<img src="docs/photos/07-assembly-3.jpg" width="32%">
</p>

### 8. Lamps and wand in action

<p>
<img src="docs/photos/08-in-action-1.jpg" width="48%">
<img src="docs/photos/08-in-action-2.jpg" width="48%">
</p>
<p>
<img src="docs/photos/08-in-action-3.jpg" width="48%">
<img src="docs/photos/08-in-action-4.jpg" width="48%">
</p>

## How it works

| Step | What happens |
|---|---|
| **1. Aim** | Opening the wand's magnetic cap (read by a Hall sensor) fires a burst of directional IR frames, each carrying a session ID. |
| **2. Handshake** | Every lamp that decodes a frame replies over ESP-NOW (Wi-Fi radio, no router). The wand counts frames per lamp and only picks a lamp that clearly heard more than the others, so it never guesses when the aim is ambiguous. |
| **3. Transfer** | The wand decides from its stack and the lamp's state: a **lit** lamp is **captured** (lamp fades out, color pushed onto the wand), a **dark** lamp gets the top color **released** into it, and a lit lamp with the give button held (or a full wand) gets the colors **mixed**. The lamp acknowledges, and both sides save state to flash so they survive a power cycle. |

During each transfer the wand plays light (an LED stick shows the stored colors as stacked slots and a
ring shows the active color), haptics (two vibration motors sweep front-to-back or back-to-front) and sound
(a whoosh through an I²S speaker).

### Hardware

| Part | Board and components |
|---|---|
| Wand | Seeed XIAO ESP32-S3; IR LED; Hall sensor + magnet on the cap; L293D driving two vibration motors; NS4168 I²S amp and 4 Ω speaker; 74AHCT125 level shifter; 8-pixel NeoPixel stick + 12-pixel ring; optional "give" button |
| Lamps 01–03 | ESP32-C3 SuperMini, IR receiver, NeoPixel ring, 3D-printed shade |
| Lamp 04 | Classic ESP32 dev board, IR receiver, NeoPixel ring |

Wiring: [bench/SETUP.md](bench/SETUP.md) (wand pin map) and [hardware/](hardware/README.md) (perfboard rev C wiring, assembly and bring-up notes).

## How to run it

### Requirements

- [Arduino IDE 2](https://www.arduino.cc/en/software) or `arduino-cli`, with the **esp32 by Espressif** core 3.x
- Libraries: **Adafruit NeoPixel 1.15.5** and **IRremote 4.7.1**
- For the host tests: Python 3 and a C++17 compiler

### Flash the boards

All roles build from one sketch, [`bench/Deluminator/Deluminator.ino`](bench/Deluminator/Deluminator.ino). The board you select picks the role.

1. **Wand:** open the sketch, select **XIAO_ESP32S3** and upload. Open Serial Monitor at 115200, reset, and copy the MAC address from the `[ESP-NOW]` line.
2. Paste that MAC into `ControllerMac` in [`bench/Deluminator/Config.h`](bench/Deluminator/Config.h).
3. **Lamps 01–03:** set `DELUMINATOR_LAMP_ID` to 1, 2 or 3 at the top of `Config.h`, select **ESP32C3 Dev Module** (USB CDC on boot enabled) and upload to each C3.
4. **Lamp 04:** select **ESP32 Dev Module** and upload to the classic ESP32 (its ID is fixed at 4).
5. Power everything up. Lamps start lit as red, green, blue and amber, and the wand starts empty.

Or from the command line:

```sh
make deluminator-compile   # compiles wand, C3 lamp and classic ESP32 lamp
make test                  # host tests for the protocol, stack, mixing and decision logic
```

If `arduino-cli` isn't on your `PATH`, pass it in, e.g.
`make deluminator-compile ARDUINO_CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"`.

### Use it

1. Aim the wand at a lit lamp and **open the cap**. The lamp fades and the wand's light fills up.
2. Close the cap, walk to a dark lamp, aim, and open the cap again to release the light.
3. Capture several lamps to stack colors, then hold **give** (or fill the wand) while aiming at a lit lamp to mix them.
4. To reset the demo, send `R` in the wand's Serial Monitor. This resets the wand and all lamps.

Serial commands (115200 baud, send `?` for help): `s` status, `o`/`c` simulate the cap opening/closing, `r` reset one board, `R` reset everything.
See the [bench guide](bench/README.md#deluminator-firmware) for details.

## Repository layout

| Path | Contents |
|---|---|
| [`bench/Deluminator/`](bench/Deluminator/) | **Final firmware** (wand + lamps). Pure logic in `src/core/` is host-tested; `src/wand/` and `src/lamp/` hold the hardware code |
| `bench/<Sketch>/` | Standalone subsystem test sketches (IR, haptics, speaker, Hall sensor, LED strip, lamp ring) |
| [`bench/results/`](bench/results/README.md) | Dated bench test reports and evidence |
| [`hardware/`](hardware/README.md) | Perfboard plan, rev C wiring, assembly and bring-up guides |
| `tests/` | Host-side C++ and Python tests (`make test`) |
| `scripts/` | Serial observer, browser dashboard, audio clip converter |
| `assets/sounds/` | Source audio for the wand's cues |
| [`docs/PROJECT.md`](docs/PROJECT.md) | Design decisions and test status |
| `docs/photos/` | Build photos |
| `platformio.ini`, `src/`, `include/` | Earlier PlatformIO IR prototype ([guide](docs/legacy-platformio.md)) |

## Related work

- Yao et al. 2020. *LUEUR: Exploring the tangible interaction of light by visuo-haptic illusions.* DIS '20 Companion. https://doi.org/10.1145/3393914.3395820
- Ullmer, Ishii and Glas. 1998. *MediaBlocks: physical containers, transports, and controls for online media.* SIGGRAPH '98.
