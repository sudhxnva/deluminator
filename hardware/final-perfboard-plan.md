# Provisional final perfboard plan

The hand-soldered perfboard is still a design proposal. Component sourcing
is in progress and assembly is pending. Firmware integration continues on
the existing XIAO ESP32-S3 breadboard.
[Bench setup](../bench/SETUP.md)

## Proposal from the project brief

| Area | Proposed design |
|---|---|
| Controller and enclosure | XIAO ESP32-S3 on approximately 33 × 71 mm isolated-pad perfboard, within a 35 × 100 mm target envelope in the cylindrical wand. |
| Power | One USB power bank and a USB power breakout or equivalent harness feed a dedicated 5 V distribution bus. Peripherals draw from the bus directly. A Schottky diode and removable jumper provide isolation for external power during USB debugging. |
| Logic levels | A 74AHCT125 would translate DIN, LRCLK, BCLK and WS2812B data from 3.3 V to 5 V. |
| Haptics | Retain the tested L293D or consider two independent low-side MOSFET drivers with gate resistors, pull-down resistors and motor flyback protection. |
| Infrared | Support the existing two-connection transmitter module or a bare IR LED with an external driver. A Vishay TSAL6100 is a candidate if available. Reliable command delivery at about 7–9 ft is the goal. [Bench IR findings](../bench/results/ir-findings.md) |
| Off-board wiring | Wire the IR emitter, single Hall sensor, speaker and two coin motors off the perfboard so each can be positioned in the enclosure. The hinged cap carries the Hall sensor's magnet. |

## Drawing references

The supplied standalone `schematic.pdf` is marked Rev B. The editable
schematic in `Deluminator_KiCad` is marked Rev A. The separate mirrored
bottom-wiring PDF is also a design reference. The earlier mechanical
concept remains in the local archive. [Archive location](README.md#local-design-archive)

## Open decisions and validation

- **Motor drive and supply.** L293D or individual MOSFET drivers, the actual
  loaded operating voltage and rated voltage of the motors, and whether a
  MOSFET design needs a separate motor supply.
- **IR emitter and drive.** Availability of the higher-performance LED and
  the appropriate drive current and current-limiting resistor for the
  selected emitter.
- **GPIO and LEDs.** Final pin assignments, LED types and counts, and
  whether the tip shares the strip's data line.
- **Power bank.** Behavior under simultaneous peripheral loads and at
  low-current idle, including whether the bank stays on.
- **Mechanical fit.** Component placement, wiring clearance and cap
  movement inside the enclosure.
- **Parts and validation.** Final component availability, BOM, and
  integrated hardware validation with the selected parts and wiring.
