# Perfboard rev C - L293D haptics

Derived from `Deluminator_KiCad_revB`. Same 13-column perfboard, now 30 rows, same XIAO, U3
(74AHCT125) and end-block pad positions. Only the haptic driver, the IR switch
and the bulk caps changed. Status: **KiCad project regenerated and checked in
software; not bench-tested.** Open `Deluminator.kicad_pro`. Lay it out from
`out/top_side.png` and `out/bottom_side.png`.

Rebuild everything with `./make.sh` (uses the KiCad.app bundled Python and
`kicad-cli`; override with `KPY` and `KCLI`). The generators were ported from
KiCad 7 to KiCad 10.

Regenerate the drawings after editing `gen/spec.py`:

    cd gen
    python3 -I -c "import sys,runpy; sys.path.insert(0,'.'); sys.argv=['r','../out/top_side.png','../out/bottom_side.png']; runpy.run_path('render.py',run_name='__main__')"
    python3 -I -c "import sys,runpy; sys.path.insert(0,'.'); runpy.run_path('render_extra.py',run_name='__main__')"
    python3 -I -c "import sys,runpy; sys.path.insert(0,'.'); runpy.run_path('bom.py',run_name='__main__')"

## What changed vs rev B

| Rev B | Rev C | Why |
|---|---|---|
| Q1, Q2 TN0702N3, D1, D2 flybacks | **U4 L293D** (DIP-16, pin 1 at col 11 row 16) | MOSFETs unavailable, IRLZ44 too big. The L293D has internal clamp diodes. |
| Motor between +5V and drain | Motor between a Y pair (1Y-2Y, 3Y-4Y) | Matches the bench wiring. About 3.8 V at the motor from a 5.2 V bank. |
| Gate R1/R2 100R, pull-downs R4/R5 | Same parts, now on EN1,2 (pin 1) and EN3,4 (pin 9) | Series resistor plus pull-down keeps the motors off while the ESP32 boots. |
| - | C6 100nF across VCC1 | Logic-supply decoupling. |
| Q3 TN0702N3, R3 100R | **Q3 2N3904, R3 1k** | Same E-B-C in-line order as S-G-D, so it drops into the same 3 holes. |
| C1, C2 100uF 10V 5 mm at cols 4-7 | 100uF 50V (7.5 x 12 mm) at col 3, rows 13/14 and 20/21 | They were touching. Leads are bent to 2.54 mm. |
| C4 220uF 10V | 220uF 16V | Same footprint. |

L293D fixed-direction wiring: pins 2 and 10 (1A, 3A) high (+5V), pins 7 and 15
(2A, 4A) low (GND), pins 4, 5, 12, 13 GND, pin 8 (VCC2) and pin 16 (VCC1) +5V.
Swap a motor's two leads to reverse it.

J2/J3 are now motor pads (A, B), on rows 24-25. They no longer carry +5V.

## Firmware pins (rev C and rev B are identical here)

| Signal | XIAO pin | Note |
|---|---|---|
| EN1,2 (motor 1) | D3 | via R1 |
| EN3,4 (motor 2) | D4 | via R2 |
| IR | D8 | via R3 to Q3 or the IR module |
| Hall | D10 | |
| LED data | D5 | via U3 |
| I2S BCLK / LRCLK / DOUT | D0 / D1 / D2 | via U3 |
| unused | D6, D7, D9 | D6 = GPIO43 UART TX toggles at boot, so no motor enable there |

**Firmware:** `bench/Deluminator/Config.h` has this map as wiring 2. It defaults to wiring 1 (the bench rig); set `#define DELUMINATOR_WAND_WIRING 2`, or compile with `--build-property compiler.cpp.extra_flags=-DDELUMINATOR_WAND_WIRING=2`, before uploading to the perfboard. Both compile; neither has run on the perfboard.

## Checks run

- KiCad 10 ERC (`kicad-cli sch erc`): 0 violations. DRC: 0 unconnected pads, 0
  footprint errors, 19 courtyard-overlap warnings (24 on rev B; the new ones are
  R4, R5, C6 and J2/J3/J9 next to the U4 socket, all standing parts or pads
  outside the DIP body).
- Spec, schematic and PCB netlists are identical (31 nets).
- `spec.py` has no hole claimed by two nets (bare wires and pads).
- With the 25 routed Kynar wires and 48 bare segments, every one of the 31 nets
  is connected and no two nets merge.
- Cross-section (`out/cross_section.png`) assumes a 36 mm tube ID. C1/C2 have
  0.9 mm margin there. **Measure your tube.** The assumption is not your tube.
- Not checked: the real 100uF/50V lead spacing, DRC/ERC in KiCad, and any
  physical fit of the L293D socket. Dry-fit before soldering.

## Speaker pop when USB-C is plugged into the ESP32

Rev B only partly covers this. R14-R17 (100k) keep the U3 inputs low while the
ESP32 resets, but the 74AHCT125 outputs stay driven, and the amp module's own
inputs are not pulled down. A pop on plug-in usually comes from the I2S lines or
the 5 V rail glitching while the ESP32 re-enumerates over USB.

Things to try, cheapest first:

1. Find out whether it pops on a plain USB charger or only on a PC. Pull JP1 while
   the XIAO USB-C is in a PC so the bank and the PC are not both feeding 5 V.
2. In firmware, do not start I2S until after setup, and write a few ms of silence
   before the first sound.
3. Hardware, if it persists: tie U3's 2OE, 3OE, 4OE (pins 4, 10, 13, now to GND) to
   a spare GPIO (D9) with a 100k pull-up to 3V3. Add 100k pull-downs from the
   three I2S lines on the amp side to GND. The amp then sees low levels, not
   garbage, until the firmware enables the buffers. Not drawn in rev C.

## Power

The XIAO 5V pin is fed from the bank through D3 (Schottky) and JP1 (rev B,
unchanged). A 5 V / 2 A bank covers the estimated load (about 1.5 A peak:
amp ~0.6 A, LEDs ~0.35 A, XIAO ~0.3 A, motors ~0.2 A). Some banks switch off
at low idle current, so check that yours stays on with only the ESP32 running.

## Enclosure fit (octagonal tube)

Assumption: 38 mm is the **inner** flat-to-flat width (41.1 mm corner to corner).
The 33 mm board lies along a vertex-to-vertex axis, parts up, shifted 3 mm toward
the solder side. `out/cross_section.png` and `gen/render_extra.py` (`R_IN`, `R_ALT`,
`DY`) hold the numbers.

The end block (J1-J9) uses **columns 2-10 only**. Standing DuPont plugs (about
17 mm) fit there; on columns 0, 1, 11 and 12 they would hit the tube wall. The
+5V and GND bus wires on cols 5 and 4 now stop at row 23 and feed the end-block
rails (row 26 +5V, row 27 GND) through insulated wires.

| Item | Margin at 38 mm | Margin at 36 mm |
|---|---|---|
| C1/C2 (7.5 x 12 mm), C4, U4, U3, XIAO | 3.7 to 8.9 mm | 2.7 to 7.9 mm |
| End-block headers, unmated (8.5 mm, cols 2-10) | 6.0 mm | 5.0 mm |
| End-block headers with 17 mm plugs seated (cols 2-10) | 0.95 mm | -0.05 mm |
| Solder side (joints + wires, 3 mm) | 1.4 mm | 0.4 mm |

End-block pads: J8 (2,25-26), J4 (3,25-27), J5 (4,25-27), J2 (6-7,25), J3 (8-9,25),
J1 (10,25-27), J9 (5-9,24). J2/J3 are horizontal pairs, J9 a horizontal 5-pin row.

## Row changes (rev C.1)

- **One extra front row.** Everything moved one row away from the USB end, so row 0
  is free for the USB-C power breakout. J10 is now GND at (7,0) and VBUS at (8,0),
  joined to the buses by two insulated wires (W1 +5V, W13 GND). That matches the
  breakout's pads in the listing photo (CC2 D+ D- CC1 GND VBUS) at (3..8, 0), which
  puts the pads in that left-to-right order only if the breakout is mounted upside
  down with its port facing the front. Mounted component-side up with the port to the
  front, the order reverses (VBUS at the left): then wire to the pads instead of
  plugging its pins into row 0. Its body hangs off the front
  edge (dashed outline in `top_side.png`). The XIAO's PCB and USB shell sit just over
  row 0, so soldering the breakout's pins there will be tight: dry-fit it, or wire it
  instead. The breakout's port blocks the XIAO's own USB-C port, so plan how you
  reprogram.
- **One extra row for U3.** The 14-pin 74AHCT125 sits in a 16-pin socket at rows 9-16.
  The socket's pin 8 at (9,16) and pin 9 at (6,16) stay empty. L293D (U4) moved to rows
  18-25.
- **Size:** 13 x 30 holes, about 33 x 76 mm.
- **End-block coordinates** are two rows higher than the list above: J8 (2,27-28),
  J4 (3,27-29), J5 (4,27-29), J2 (6-7,27), J3 (8-9,27), J1 (10,27-29), J9 (5-9,26).
- **Check the breakout's CC resistors.** The listing photo shows them marked 221
  (220 ohm). A USB-C bank needs 5.1 k from each of CC1 and CC2 to GND to supply 5 V.
