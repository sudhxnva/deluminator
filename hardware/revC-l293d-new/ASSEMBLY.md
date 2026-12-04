# Rev C assembly guide

How to turn the drawings into solder joints. Hole coordinates are **(column, row)**:
column 0-12 left to right and row 0-29 from the USB end, as seen from the
**component side** (`out/top_side.png`). Row 0 is the free front row (the USB-C power breakout's pins go there); the XIAO's pins are rows 1-7.

## The four kinds of connection

| What | In the drawings | What you do |
|---|---|---|
| **Component lead** | Part sits on its holes in `top_side.png` | Push the leads through from the top, solder underneath. |
| **Bare wire / rail** | Grey lines with a coloured core in `bottom_side.png`; `bare_wire_list.csv` | Lay 22 AWG tinned wire flat on the underside along the listed holes. It touches every pad it crosses, so solder it at each hole it passes. Every hole it crosses is the same net (checked). |
| **Short bridge** | The 2-hole "solder trail / bent lead" rows in `bare_wire_list.csv` | Join two neighbouring pads with a solder blob, or a clipped component lead bent over. |
| **Insulated jumper** | Coloured lines labelled `W1`..`W30` in `bottom_side.png`; `wire_list.csv` | Cut the listed length of Kynar (30 AWG) or the listed gauge, strip 2 mm, solder one end to each listed hole on the underside. Run them over the surface; they do not pass through the board. |

`bottom_side.png` is the **solder side, mirrored**: column 12 is on the LEFT.
The view from the component side is `top_side.png`. Turn the board over left to
right (like a page), and the two drawings line up.

## Using KiCad and the 3D view

- The **3D view shows parts only**. It will not show your rails or jumpers, so it
  is good for checking fit, not for deciding where to solder.
- In the **PCB editor** the wiring is drawn as tracks: `B.Cu` = bare wire and
  solder bridges, `In1.Cu`..`In4.Cu` = insulated jumpers (the four layers only keep
  crossing wires apart; physically they are all just wires on the underside).
  Open the **Appearance panel** (right side), click the eye next to a layer to
  show only that one, e.g. only `B.Cu` to see the rails.
- To follow one signal: Appearance panel -> **Nets** tab -> pick a net such as
  `+5V`. Its pads and tracks highlight.
- The easiest reading aid is `out/bottom_side.png` plus the two CSVs below.

## Build order

1. **Cut the board** (13 x 28 holes, see the trimming notes).
2. **Low parts first, then taller ones.** Resistors and diodes (D3, D5 lie flat), C3, C6, Q3, then the sockets (U3 DIP-14, U4 DIP-16), JP1, the headers J1-J9, then C1, C2, C4. Check polarity: cap stripe = minus, diode band = cathode, IC pin 1 at the USB end (U3 on the col-9 side, row 9; U4 on the col-11 side, row 18). U3 is a 14-pin IC in a **16-pin socket** at rows 9-16: pin 1 of the IC goes in socket pin 1 (9,9), and socket positions (9,16) and (6,16) stay empty.
3. **XIAO last** on its male headers. J10 is two holes in the free front row (GND at (7,0), VBUS at (8,0)): wire the USB-C power breakout to them, or solder its pins there. Two insulated wires (W1, W13) join them to the +5V and GND buses.
4. **Bare wires and bridges** from the first table.
5. **Insulated jumpers** from the second table.
6. **Continuity checks** (below) before any power.

## Continuity checks (no power)

- J10 VBUS (8,0) to J10 GND (7,0): must read open. Beep = a short.
- Each header's +5V pin to J10 VBUS (8,0), each GND pin to J10 GND (7,0): must beep.
- Spot-check a few jumpers end to end with the table below.




## Bare wires and bridges

Long runs (3+ holes) are real wire; two-hole rows are just a bridge.

| ID | Net | Holes (col,row) | What to do |
|---|---|---|---|
| B1 | +5V | (5,1) -> (5,25) | Lay 22 AWG tinned wire, solder at each lead (61.0 mm) |
| B2 | +5V | (2,28) -> (11,28) | Lay 22 AWG tinned wire, solder at each lead (22.9 mm) |
| B3 | +5V | (6,9) -> (5,9) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B4 | GND | (4,1) -> (4,23) | Lay 22 AWG tinned wire, solder at each lead (55.9 mm) |
| B5 | GND | (3,2) -> (4,2) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B6 | GND | (3,29) -> (12,29) | Lay 22 AWG tinned wire, solder at each lead (22.9 mm) |
| B7 | GND | (12,29) -> (12,1) | Lay 22 AWG tinned wire, solder at each lead (71.1 mm) |
| B8 | GND | (11,1) -> (12,1) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B9 | GND | (11,2) -> (12,2) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B10 | GND | (11,3) -> (12,3) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B11 | GND | (11,6) -> (12,6) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B12 | GND | (9,9) -> (8,9) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B13 | GND | (9,12) -> (8,12) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B14 | GND | (8,15) -> (12,15) | Lay 22 AWG tinned wire, solder at each lead (10.2 mm) |
| B15 | GND | (8,9) -> (8,15) | Lay 22 AWG tinned wire, solder at each lead (15.2 mm) |
| B16 | GND | (6,10) -> (7,10) -> (8,10) | Bridge the pads with solder or a bent lead (5.1 mm) |
| B17 | GND | (7,10) -> (7,13) -> (6,13) | Lay 22 AWG tinned wire, solder at each lead (10.2 mm) |
| B18 | GND | (2,9) -> (4,9) | Bridge the pads with solder or a bent lead (5.1 mm) |
| B19 | GND | (8,21) -> (12,21) | Lay 22 AWG tinned wire, solder at each lead (10.2 mm) |
| B20 | GND | (8,22) -> (12,22) | Lay 22 AWG tinned wire, solder at each lead (10.2 mm) |
| B21 | GND | (7,19) -> (8,19) -> (9,19) -> (9,20) -> (9,21) | Lay 22 AWG tinned wire, solder at each lead (10.2 mm) |
| B22 | GND | (7,22) -> (8,22) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B23 | GND | (11,24) -> (12,24) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B24 | GND | (3,23) -> (4,23) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B25 | GND | (3,14) -> (4,14) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B26 | +5V | (11,25) -> (11,28) | Lay 22 AWG tinned wire, solder at each lead (7.6 mm) |
| B27 | MOT1_EN | (11,17) -> (11,18) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B28 | MOT2_EN | (7,23) -> (7,24) -> (7,25) -> (8,25) | Bridge the pads with solder or a bent lead (7.6 mm) |
| B29 | XIAO_5V | (0,1) -> (3,1) | Bridge the pads with solder or a bent lead (7.6 mm) |
| B30 | VJP | (0,5) -> (1,5) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B31 | +3V3 | (3,3) -> (2,3) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B32 | HALL | (3,4) -> (2,4) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B33 | IR_PWM | (3,6) -> (2,6) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B34 | IR_G | (2,7) -> (1,7) -> (1,10) -> (2,10) | Bridge the pads with solder or a bent lead (12.7 mm) |
| B35 | IR_G | (2,10) -> (3,10) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B36 | IR_D | (2,11) -> (0,11) | Bridge the pads with solder or a bent lead (5.1 mm) |
| B37 | I2S_BCLK_3V3 | (9,1) -> (10,1) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B38 | I2S_LRCLK_3V3 | (9,2) -> (10,2) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B39 | I2S_DOUT_3V3 | (9,3) -> (10,3) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B40 | MOT1_PWM | (9,4) -> (10,4) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B41 | MOT2_PWM | (9,5) -> (10,5) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B42 | LED_3V3 | (9,6) -> (10,6) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B43 | LED_5V | (9,11) -> (10,11) | Bridge the pads with solder or a bent lead (2.5 mm) |
| B44 | I2S_LRCLK_5V | (9,14) -> (10,14) | Bridge the pads with solder or a bent lead (2.5 mm) |

## Insulated jumpers

Cut length includes 5 mm at each end for stripping. `hole` = a hole on a bare rail with no part in it.

| ID | Net | From | To | Cut | Wire |
|---|---|---|---|---|---|
| W1 | +5V | J10.1 (8,0) | hole (5,1) | 25 mm | red, 24 AWG insulated |
| W2 | +5V | hole (5,20) | C6.1 (7,20) | 20 mm | red, 24 AWG insulated |
| W3 | +5V | hole (5,22) | C1.1 (3,22) | 20 mm | red, 24 AWG insulated |
| W4 | +5V | hole (5,15) | C2.1 (3,15) | 20 mm | red, 24 AWG insulated |
| W5 | +5V | hole (5,24) | U4.10 (8,24) | 20 mm | red, 24 AWG insulated |
| W6 | +5V | hole (5,25) | hole (6,28) | 25 mm | red, 24 AWG insulated |
| W7 | +5V | hole (9,28) | J9.4 (8,26) | 20 mm | red, 24 AWG insulated |
| W8 | +5V | hole (5,16) | U4.16 (8,18) | 25 mm | red, 24 AWG insulated |
| W9 | +5V | hole (5,7) | JP1.2 (1,6) | 25 mm | red, 24 AWG insulated |
| W10 | +5V | U4.16 (8,18) | U4.2 (11,19) | 25 mm | red, 24 AWG insulated |
| W11 | GND | hole (4,13) | U3.10 (6,13) | 20 mm | black, 24 AWG insulated |
| W12 | GND | hole (12,26) | J9.5 (9,26) | 20 mm | black, 24 AWG insulated |
| W13 | GND | hole (4,1) | J10.2 (7,0) | 25 mm | black, 24 AWG insulated |
| W14 | I2S_BCLK_3V3 | U1.1 (9,1) | U3.12 (6,11) | 45 mm | blue, 30 AWG Kynar |
| W15 | I2S_LRCLK_3V3 | R15.2 (10,2) | U3.5 (9,13) | 45 mm | blue, 30 AWG Kynar |
| W16 | I2S_DOUT_3V3 | U1.3 (9,3) | U3.9 (6,14) | 50 mm | blue, 30 AWG Kynar |
| W17 | LED_3V3 | R14.2 (10,6) | U3.2 (9,10) | 25 mm | yellow, 30 AWG Kynar |
| W18 | HALL | R8.2 (2,4) | D5.2 (0,21) | 60 mm | violet, 30 AWG Kynar |
| W19 | I2S_DOUT_5V | U3.8 (6,15) | R18.2 (6,17) | 20 mm | blue, 30 AWG Kynar |
| W20 | I2S_BCLK_5V | U3.11 (6,12) | R19.2 (7,17) | 30 mm | blue, 30 AWG Kynar |
| W21 | LED_DIN | R10.1 (11,11) | J1.1 (10,27) | 55 mm | yellow, 30 AWG Kynar |
| W22 | AMP_LRCLK | R20.1 (11,14) | J9.2 (6,26) | 60 mm | blue, 30 AWG Kynar |
| W23 | AMP_DIN | R18.1 (6,18) | J9.1 (5,26) | 35 mm | blue, 30 AWG Kynar |
| W24 | AMP_BCLK | R19.1 (7,18) | J9.3 (7,26) | 35 mm | blue, 30 AWG Kynar |
| W25 | MOT1_EN | R1.1 (11,4) | R4.2 (11,17) | 50 mm | green, 30 AWG Kynar |
| W26 | MOT2_EN | R2.1 (11,5) | U4.9 (8,25) | 70 mm | green, 30 AWG Kynar |
| W27 | MOT1_A | U4.3 (11,20) | J2.1 (6,27) | 50 mm | green, 26 AWG insulated |
| W28 | MOT1_B | U4.6 (11,23) | J2.2 (7,27) | 35 mm | green, 26 AWG insulated |
| W29 | MOT2_A | U4.11 (8,23) | J3.1 (8,27) | 25 mm | green, 26 AWG insulated |
| W30 | MOT2_B | U4.14 (8,20) | J3.2 (9,27) | 35 mm | green, 26 AWG insulated |
| W31 | IR_G | hole (1,10) | J4.1 (3,27) | 60 mm | white, 30 AWG Kynar |
| W32 | IR_K | R11.2 (0,15) | J8.1 (2,27) | 50 mm | white, 30 AWG Kynar |
| W33 | HALL_EXT | D5.1 (0,24) | J5.1 (4,27) | 35 mm | violet, 30 AWG Kynar |
