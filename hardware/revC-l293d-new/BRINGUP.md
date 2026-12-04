# Rev C bring-up: phases and continuity checks

Hole = (column, row) as in `ASSEMBLY.md`. Meter on continuity (beep) unless it says
resistance or volts. Work from the solder side with the bottom drawing next to you.
Do the phases in order and fix anything that fails before going on.
Written for a board with the XIAO and the IC sockets soldered, and the USB-C
breakout not fitted yet. **Not tested on hardware.**

Keep U3 (74AHCT125) and U4 (L293D) **out of their sockets** until Phase 3 is done.
Keep the JP1 shunt **off** until Phase 3.

## Phase 0: look first

- XIAO pins and every socket pin: no solder bridges between neighbours (check with a lens).
- Socket pin 1 at the USB end: U3 socket at (9,9), U4 socket at (11,18). Socket positions
  (9,16) and (6,16) are the unused DIP-16 pair.
- Cap and diode polarity (stripe = minus, band = cathode).

## Phase 1: bare rails only (before jumpers)

Fit the bare wires from `ASSEMBLY.md` B1-B26 (rails and buses) and the short bridges.

| Test | Expect |
|---|---|
| +5V bus (5,5) to GND bus (4,5) | **open** (no beep) |
| +5V bus (5,5) to GND bus (12,5) | **open** |
| +5V bus (5,5) to rail row 28 (6,28) | **open**: the bus stops at row 25, and the row-28 rail is only tied to it by jumper W6 (Phase 2) |
| GND bus (4,5) to GND bus (12,5) | open until jumper W11 is fitted (Phase 2); then beep |
| GND rail row 29 (3,29) to (10,29) | beep (B6) |
| U4 pin 8 (11,25) to rail row 28 (11,28) | beep (B26) |

## Phase 2: power jumpers (24 AWG, W1-W13)

Fit W1-W13 (all +5V and GND jumpers, including the two at J10).

| Test | Expect |
|---|---|
| J10 VBUS (8,0) to +5V bus (5,5) | beep (W1) |
| J10 GND (7,0) to GND bus (4,5) | beep (W13) |
| **J10 VBUS (8,0) to J10 GND (7,0)** | **open**. A beep here is a +5V to GND short: stop. |
| (8,0) to each of: C4+ (5,19), C1+ (3,22), C2+ (3,15), C3+ (5,9), C6+ (7,20), U3 socket pin 14 (6,9), U4 socket pins 8, 16, 2, 10 = (11,25), (8,18), (11,19), (8,24) | beep |
| (8,0) to rail pins J8.2 (2,28), J4.2 (3,28), J5.2 (4,28), J1.2 (10,28), J9.4 (8,26) | beep |
| (7,0) to each of: C4- (4,19), C1- (3,23), C2- (3,14), C3- (4,9), C6- (7,19), XIAO GND (3,2) | beep |
| (7,0) to U3 socket pins 1, 4, 7, 10, 13 = (9,9), (9,12), (9,15), (6,13), (6,10) | beep |
| (7,0) to U4 socket pins 4, 5, 7, 12, 13, 15 = (11,21), (11,22), (11,24), (8,22), (8,21), (8,19) | beep |
| (7,0) to J4.3 (3,29), J5.3 (4,29), J1.3 (10,29), J9.5 (9,26) | beep |
| XIAO 5V pad (3,1) to +5V bus | **open** (JP1 shunt off, D3 in the way) |

## Phase 3: first power-up (no ICs in, JP1 off)

No breakout yet, so use a 5 V source with a current limit of 100 mA or less (bench
supply, or a USB cable's 5 V and GND). Connect it to J10: + to (8,0), GND to (7,0).

1. Current draw: should be near zero (only capacitor charging). If it is more than a few mA, or
   anything is warm, disconnect and look for a short.
2. Volts: 5.0 V at (5,5), (11,28), (8,26) against GND (4,5).
3. Disconnect. Fit the JP1 shunt and power again. XIAO 5V pad (3,1) should read about
   4.6-4.8 V (D3 drops about 0.3 V). XIAO 3V3 pad (3,3) should read 3.3 V.
4. Disconnect power before the next phase.

## Phase 4: XIAO side and the level shifter (U3)

Fit the 3.3 V jumpers W14-W18 and the pull-downs R14-R17, R8, then the 5 V side R10, R18-R20 and
W19-W24. Power off, **U3 still out**.

| Test | Expect |
|---|---|
| XIAO D0 (9,1) to U3 socket pin 12 (6,11) | beep (BCLK, W14) |
| XIAO D1 (9,2) to U3 socket pin 5 (9,13) | beep (LRCLK, W15) |
| XIAO D2 (9,3) to U3 socket pin 9 (6,14) | beep (DOUT, W16) |
| XIAO D5 (9,6) to U3 socket pin 2 (9,10) | beep (LED data, W17) |
| Each of D0, D1, D2, D5 to GND | about **100 k** (R17, R15, R16, R14) |
| U3 pin 11 (6,12) to J9.3 (7,26) | about 47 ohm (BCLK_5V through R19) |
| U3 pin 8 (6,15) to J9.1 (5,26) | about 47 ohm (DOUT_5V through R18) |
| U3 pin 6 (9,14) to J9.2 (6,26) | about 47 ohm (LRCLK_5V through R20) |
| U3 pin 3 (9,11) to J1.1 (10,27) | about 330 ohm (LED data through R10) |
| Socket pins (9,16) and (6,16) | not connected to anything |

Then insert U3 (pin 1 at (9,9)), power as in Phase 3, check it is not warm, and read
5 V at U3 pin 14 (6,9).

## Phase 5: haptics (L293D, U4)

Fit R1, R2, R4, R5, C6, wires W25-W30 and the motor pads. Power off, **U4 still out**.

| Test | Expect |
|---|---|
| XIAO D3 (9,4) to U4 socket pin 1 (11,18) | about **100 ohm** (R1) |
| XIAO D4 (9,5) to U4 socket pin 9 (8,25) | about 100 ohm (R2) |
| Pin 1 (11,18) to GND and pin 9 (8,25) to GND | about **100 k** (R4, R5) |
| U4 pin 3 (11,20) to J2.1 (6,27); pin 6 (11,23) to J2.2 (7,27) | beep |
| U4 pin 11 (8,23) to J3.1 (8,27); pin 14 (8,20) to J3.2 (9,27) | beep |
| Pins 2, 8, 10, 16 to +5V; pins 4, 5, 7, 12, 13, 15 to GND | beep (as in Phase 2) |

Insert U4 (pin 1 at (11,18)) with **no motors connected**, power up, check current is low and
nothing is warm, then connect a motor to J2 and run the haptic test at 50% duty.

## Phase 6: IR and Hall

| Test | Expect |
|---|---|
| Q3 2N3904 with the meter on diode mode, base (2,10) to emitter (2,9) and collector (2,11) | about 0.6-0.7 V one way, open the other |
| XIAO D8 (3,6) to Q3 base (2,10) | about **1 k** (R3) |
| Q3 base to GND | about 100 k (R6) |
| J8.1 (2,27) to Q3 collector (2,11) | about 47 ohm (R11) |
| XIAO D10 (3,4) to 3V3 (3,3) | about 10 k (R8) |
| HALL pad (0,21) to J5.1 (4,27) | one-way through D5: 0.2-0.4 V diode drop, open the other way |

Fit the TSAL6200 at J8 (cathode to J8.1). Run the IR test.

## Phase 7: USB-C breakout and the speaker

- Before it goes on the board, measure CC1 and CC2 to GND on the breakout. They need to be about
  5.1 k; the listing photo shows 221 (220 ohm), which a USB-C bank will not accept.
- With the breakout on J10, repeat the Phase 3 voltage checks from the bank.
- Set `DELUMINATOR_WAND_WIRING` to 2 in `Config.h`, upload through the XIAO's USB-C
  (before the breakout blocks it), then re-run the audio and haptics tests.
- If the speaker pops at plug-in, try the firmware silence steps first (README).
