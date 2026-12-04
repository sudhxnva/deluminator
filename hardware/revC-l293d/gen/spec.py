"""
Single source of truth for the Deluminator wand perfboard - revision C (L293D haptics).

Grid convention (top view, component side):
  col 0..12 left->right, row 0..27 from the USB end (row 0) toward the far end.
  KiCad: x = X0 + col*2.54, y = Y0 + (ROWS-1-row)*2.54   (USB end at the bottom of the drawing)

Rev C changes vs rev B (derived from rev B, same 13 x 28 board, same XIAO / U3 / end-block positions):
  * The TN0702N3 motor MOSFETs and their flyback diodes are replaced by one L293D (U4, DIP-16, cols 8 and 11,
    rows 16-23).  Each coin motor sits between a Y pair (1Y-2Y, 3Y-4Y), fixed direction: 1A/3A high, 2A/4A low,
    PWM on the enable pins (EN1,2 = D3, EN3,4 = D4).  Motor sees about 3.8 V from a 5.2 V bank.
  * R1/R2 (100R) stay as enable series resistors, R4/R5 (100k) stay as enable pull-downs (motors off during boot).
  * C6 100nF at VCC1 and R5 sit OUTSIDE the U4 pin columns (col 7), never between them.  C1/C2 move to the left side so the 7.5 mm 100uF/50V caps fit.
  * Q3 (IR LED switch) is now a 2N3904 (E-B-C = same in-line order as S-G-D); R3 is 1k (base resistor).
Rev B changes vs rev A:
  * Power enters from the USB-C power breakout (power bank) on J10 straight onto the +5V/GND buses.
    The XIAO is fed from the bus through D3 (Schottky) + JP1 (removable shunt); its USB-C is debug only.
  * NS4168 module moved off-board; J9 is a 5-pad block in the module's own J8 order
    (DIN, LRCLK, BCLK, VCC, GND) with 47R series resistors R18-R20 and local bulk C2.
  * One Hall sensor only (D10/GPIO9). Second sensor, AMP_CTRL and the speaker pads removed.
  * 100R gate resistors (R1-R3) + 100k gate pull-downs (R4-R6); 1N5817 flybacks (D1, D2).
  * 100k pull-downs (R14-R17) on every 74AHCT125 input, so nothing floats during ESP32 reset.
  * 220 uF input bulk (C4), 100 uF at the LED/motor end (C1), 100 uF at the amp pads (C2).
"""
P = 2.54
COLS, ROWS = 13, 28
X0, Y0 = 100.0, 100.0

def xy(c, r):
    return (X0 + c * P, Y0 + (ROWS - 1 - r) * P)

PARTS = []
def part(ref, value, fp, sym, rot, pins, mpn='', desc='', h=0.0):
    PARTS.append(dict(ref=ref, value=value, fp=fp, sym=sym, rot=rot, pins=pins, mpn=mpn, desc=desc, h=h))

R0204V = 'Resistor_THT:R_Axial_DIN0204_L3.6mm_D1.6mm_P2.54mm_Vertical'
HDR = 'Connector_PinHeader_2.54mm:PinHeader_1x0{n}_P2.54mm_Vertical'
TO92 = 'Package_TO_SOT_THT:TO-92_Inline_Wide'

# ------------------------------------------------------------------ MCU
# XIAO pad numbering 1..14 = D0..D6, D7..D10, 3V3, GND, 5V
part('U1', 'XIAO ESP32-S3', 'Deluminator:XIAO_ESP32S3_THT', 'Deluminator:XIAO_ESP32S3', 180, {
    '1': ('I2S_BCLK_3V3', (9, 0)),  '2': ('I2S_LRCLK_3V3', (9, 1)), '3': ('I2S_DOUT_3V3', (9, 2)),
    '4': ('MOT1_PWM', (9, 3)),      '5': ('MOT2_PWM', (9, 4)),      '6': ('LED_3V3', (9, 5)),
    '7': (None, (9, 6)),            # D6 / GPIO43 = U0TXD, toggles with the ROM boot log -> left unused
    '8': (None, (3, 6)),            # D7 / GPIO44 = U0RXD -> spare
    '9': ('IR_PWM', (3, 5)),        # D8 / GPIO7
    '10': (None, (3, 4)),           # D9 / GPIO8 -> spare
    '11': ('HALL', (3, 3)),         # D10 / GPIO9
    '12': ('+3V3', (3, 2)), '13': ('GND', (3, 1)), '14': ('XIAO_5V', (3, 0)),
}, mpn='Seeed 113991114', desc='MCU module on 2x7 male headers', h=8.4)

# ------------------------------------------------------------------ power entry
# J10: wires from the USB-C power breakout. Holes sit under the XIAO, so the two wires are
# inserted from the SOLDER side and soldered to the bus wires there (see assembly notes).
part('J10', 'PWR_IN', HDR.format(n=2), 'Connector_Generic:Conn_01x02', 270, {
    '1': ('+5V', (5, 0)), '2': ('GND', (4, 0))}, desc='5 V in from USB-C breakout (22 AWG), solder side')
part('C4', '220uF 16V', 'Capacitor_THT:CP_Radial_D6.3mm_P2.50mm', 'Device:C_Polarized', 180, {
    '1': ('+5V', (5, 17)), '2': ('GND', (4, 17))}, mpn='6.3x11 mm radial, low ESR', desc='input bulk', h=12.5)
# XIAO feed: bus -> JP1 -> D3 -> XIAO 5V pin.  Pull JP1 while the XIAO USB-C is plugged into a PC.
part('D3', '1N5817', 'Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal', 'Device:D_Schottky', 90, {
    '1': ('XIAO_5V', (0, 0)), '2': ('VJP', (0, 4))}, mpn='1N5817 (1N5819 ok)', desc='XIAO feed, blocks backfeed (lies flat)', h=2.8)
part('JP1', 'XIAO_PWR', HDR.format(n=2), 'Jumper:Jumper_2_Open', 180, {
    '1': ('VJP', (1, 4)), '2': ('+5V', (1, 5))}, mpn='1x2 male header 2.54 mm', desc='2-pin header + shunt: fitted = XIAO runs from the bank', h=8.5)

# ------------------------------------------------------------------ level shifter
part('U3', '74AHCT125', 'Package_DIP:DIP-14_W7.62mm', 'Deluminator:74AHCT125_DIP14', 180, {
    '1': ('GND', (9, 8)),   '2': ('LED_3V3', (9, 9)),        '3': ('LED_5V', (9, 10)),
    '4': ('GND', (9, 11)),  '5': ('I2S_LRCLK_3V3', (9, 12)), '6': ('I2S_LRCLK_5V', (9, 13)),
    '7': ('GND', (9, 14)),
    '8': ('I2S_DOUT_5V', (6, 14)), '9': ('I2S_DOUT_3V3', (6, 13)), '10': ('GND', (6, 12)),
    '11': ('I2S_BCLK_5V', (6, 11)), '12': ('I2S_BCLK_3V3', (6, 10)), '13': ('GND', (6, 9)),
    '14': ('+5V', (6, 8)),
}, mpn='SN74AHCT125N + DIP-14 socket', desc='3.3 V -> 5 V buffer for I2S + LED data', h=8.0)
part('C3', '100nF', 'Capacitor_THT:C_Disc_D3.0mm_W1.6mm_P2.50mm', 'Device:C', 180, {
    '1': ('+5V', (5, 8)), '2': ('GND', (4, 8))}, mpn='50V X7R disc', desc='U3 decoupling', h=6.0)
# input pull-downs at the XIAO (bodies stand on col 11, GND lead bridged to the col-12 bus)
for ref, net, row in (('R17', 'I2S_BCLK_3V3', 0), ('R15', 'I2S_LRCLK_3V3', 1),
                      ('R16', 'I2S_DOUT_3V3', 2), ('R14', 'LED_3V3', 5)):
    part(ref, '100k', R0204V, 'Device:R', 180, {'1': ('GND', (11, row)), '2': (net, (10, row))},
         desc='U3 input pull-down (no floating input at reset)', h=6.5)
# series resistors on the 5 V side
part('R10', '330R', R0204V, 'Device:R', 180, {
    '1': ('LED_DIN', (11, 10)), '2': ('LED_5V', (10, 10))}, desc='WS2812 data series R', h=6.5)
part('R20', '47R', R0204V, 'Device:R', 180, {
    '1': ('AMP_LRCLK', (11, 13)), '2': ('I2S_LRCLK_5V', (10, 13))}, desc='I2S series R (cable damping)', h=6.5)
part('R18', '47R', R0204V, 'Device:R', 270, {
    '1': ('AMP_DIN', (6, 16)), '2': ('I2S_DOUT_5V', (6, 15))}, desc='I2S series R (cable damping)', h=6.5)
part('R19', '47R', R0204V, 'Device:R', 270, {
    '1': ('AMP_BCLK', (7, 16)), '2': ('I2S_BCLK_5V', (7, 15))}, desc='I2S series R (cable damping)', h=6.5)

# ------------------------------------------------------------------ haptic driver (L293D, fixed direction)
part('R1', '100R', R0204V, 'Device:R', 180, {
    '1': ('MOT1_EN', (11, 3)), '2': ('MOT1_PWM', (10, 3))}, desc='enable series resistor', h=6.5)
part('R2', '100R', R0204V, 'Device:R', 180, {
    '1': ('MOT2_EN', (11, 4)), '2': ('MOT2_PWM', (10, 4))}, desc='enable series resistor', h=6.5)
# DIP-16, pin 1 at (11,16); pins 1-8 down col 11, pins 9-16 back up col 8 (same convention as U3)
part('U4', 'L293D', 'Package_DIP:DIP-16_W7.62mm', 'Deluminator:L293D_DIP16', 180, {
    '1': ('MOT1_EN', (11, 16)), '2': ('+5V', (11, 17)),     '3': ('MOT1_A', (11, 18)),
    '4': ('GND', (11, 19)),     '5': ('GND', (11, 20)),     '6': ('MOT1_B', (11, 21)),
    '7': ('GND', (11, 22)),     '8': ('+5V', (11, 23)),
    '9': ('MOT2_EN', (8, 23)),  '10': ('+5V', (8, 22)),     '11': ('MOT2_A', (8, 21)),
    '12': ('GND', (8, 20)),     '13': ('GND', (8, 19)),     '14': ('MOT2_B', (8, 18)),
    '15': ('GND', (8, 17)),     '16': ('+5V', (8, 16)),
}, mpn='L293D (not L293)', desc='dual H-bridge, internal clamp diodes; socket it', h=8.0)
part('C6', '100nF', 'Capacitor_THT:C_Disc_D3.0mm_W1.6mm_P2.50mm', 'Device:C', 270, {
    '1': ('+5V', (7, 18)), '2': ('GND', (7, 17))}, mpn='50V X7R disc', desc='U4 VCC1 decoupling', h=6.0)
part('R4', '100k', R0204V, 'Device:R', 180, {
    '1': ('GND', (12, 15)), '2': ('MOT1_EN', (11, 15))}, desc='enable pull-down (motor off while ESP32 boots)', h=6.5)
part('R5', '100k', R0204V, 'Device:R', 90, {
    '1': ('GND', (7, 20)), '2': ('MOT2_EN', (7, 21))}, desc='enable pull-down (motor off while ESP32 boots)', h=6.5)

# ------------------------------------------------------------------ IR transmitter
part('R3', '1k', R0204V, 'Device:R', 270, {
    '1': ('IR_G', (2, 6)), '2': ('IR_PWM', (2, 5))}, desc='base resistor (2N3904)', h=6.5)
part('Q3', '2N3904', TO92, 'Deluminator:Q_NPN_EBC_TO92', 90, {
    '1': ('GND', (2, 8)), '2': ('IR_G', (2, 9)), '3': ('IR_D', (2, 10))},
    mpn='2N3904 (E-B-C, check datasheet)', desc='IR LED switch (E-B-C)', h=7.0)
part('R6', '100k', R0204V, 'Device:R', 180, {
    '1': ('GND', (4, 9)), '2': ('IR_G', (3, 9))}, desc='base pull-down', h=6.5)
part('R11', '47R 0.5W', 'Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal', 'Device:R', 90, {
    '1': ('IR_D', (0, 10)), '2': ('IR_K', (0, 14))}, desc='IR LED current limit (~70 mA), lies flat', h=2.6)

# ------------------------------------------------------------------ Hall (cap open/closed)
part('R8', '10k', R0204V, 'Device:R', 90, {
    '1': ('+3V3', (2, 2)), '2': ('HALL', (2, 3))}, desc='Hall pull-up to 3V3', h=6.5)
part('D5', 'BAT43', 'Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal', 'Device:D_Schottky', 270, {
    '1': ('HALL_EXT', (0, 22)), '2': ('HALL', (0, 19))}, desc='keeps the module 5 V pull-up off the GPIO (lies flat)', h=2.0)

# ------------------------------------------------------------------ bulk caps
part('C1', '100uF 50V', 'Capacitor_THT:CP_Radial_D8.0mm_P2.50mm', 'Device:C_Polarized', 90, {
    '1': ('+5V', (3, 20)), '2': ('GND', (3, 21))}, mpn='7.5 mm dia x 12 mm radial', desc='LED/haptic bulk (leads bent to 2.54 mm)', h=12.5)
part('C2', '100uF 50V', 'Capacitor_THT:CP_Radial_D8.0mm_P2.50mm', 'Device:C_Polarized', 270, {
    '1': ('+5V', (3, 14)), '2': ('GND', (3, 13))}, mpn='7.5 mm dia x 12 mm radial', desc='amp bulk (leads bent to 2.54 mm)', h=12.5)

# ------------------------------------------------------------------ external wire pads (end block)
part('J5', 'HALL', HDR.format(n=3), 'Connector_Generic:Conn_01x03', 180, {
    '1': ('HALL_EXT', (4, 25)), '2': ('+5V', (4, 26)), '3': ('GND', (4, 27))}, desc='KY-003: S, +, -')
part('J4', 'IR_MOD', HDR.format(n=3), 'Connector_Generic:Conn_01x03', 180, {
    '1': ('IR_G', (3, 25)), '2': ('+5V', (3, 26)), '3': ('GND', (3, 27))}, desc='IR module: DAT, VCC, GND (option A)')
part('J8', 'IR_LED', HDR.format(n=2), 'Connector_Generic:Conn_01x02', 180, {
    '1': ('IR_K', (2, 25)), '2': ('+5V', (2, 26))}, desc='bare 940 nm IR LED: K, A (option B)')
part('J2', 'MOTOR1', HDR.format(n=2), 'Connector_Generic:Conn_01x02', 90, {
    '1': ('MOT1_A', (6, 25)), '2': ('MOT1_B', (7, 25))}, desc='coin motor 1: either lead to each pin')
part('J3', 'MOTOR2', HDR.format(n=2), 'Connector_Generic:Conn_01x02', 90, {
    '1': ('MOT2_A', (8, 25)), '2': ('MOT2_B', (9, 25))}, desc='coin motor 2: either lead to each pin')
part('J1', 'LED', HDR.format(n=3), 'Connector_Generic:Conn_01x03', 180, {
    '1': ('LED_DIN', (10, 25)), '2': ('+5V', (10, 26)), '3': ('GND', (10, 27))}, desc='WS2812B strip: DIN, 5V, GND')
part('J9', 'AMP', HDR.format(n=5), 'Connector_Generic:Conn_01x05', 90, {
    '1': ('AMP_DIN', (5, 24)), '2': ('AMP_LRCLK', (6, 24)), '3': ('AMP_BCLK', (7, 24)),
    '4': ('+5V', (8, 24)), '5': ('GND', (9, 24))}, desc='NS4168 module J8 order: DIN, LRCLK, BCLK, VCC, GND')

# ------------------------------------------------------------------ bare tinned wire / solder trails (bottom)
BARE = [
    # +5V: J10 -> centre bus (col 5) -> rail row 26 (right half)
    ('+5V', [(5, 0), (5, 23)]),              # bus stops below the end block (cols 3-10 are connector columns)
    ('+5V', [(2, 26), (11, 26)]),            # end-block +5V rail (row 26)
    ('+5V', [(6, 8), (5, 8)]),               # U3 VCC
    # GND: J10 -> centre bus (col 4) -> end rail row 27 -> right edge bus (col 12)
    ('GND', [(4, 0), (4, 21)]),              # bus stops below the end block
    ('GND', [(3, 1), (4, 1)]),
    ('GND', [(3, 27), (12, 27)]),
    ('GND', [(12, 27), (12, 0)]),
    ('GND', [(11, 0), (12, 0)]), ('GND', [(11, 1), (12, 1)]), ('GND', [(11, 2), (12, 2)]),
    ('GND', [(11, 5), (12, 5)]),
    # U3 OE/GND network under the DIP + spine on col 8 for the gate pull-downs
    ('GND', [(9, 8), (8, 8)]),
    ('GND', [(9, 11), (8, 11)]),
    ('GND', [(8, 14), (12, 14)]),
    ('GND', [(8, 8), (8, 14)]),
    ('GND', [(6, 9), (7, 9), (8, 9)]),
    ('GND', [(7, 9), (7, 12), (6, 12)]),
    ('GND', [(2, 8), (4, 8)]),               # Q3 source
    # U4 (L293D): ground pins to the col-12 bus, supply, enable bridges
    ('GND', [(8, 19), (12, 19)]),            # pins 13 and 4 (passes pin 4 hole)
    ('GND', [(8, 20), (12, 20)]),            # pins 12 and 5
    ('GND', [(7, 17), (8, 17), (9, 17), (9, 18), (9, 19)]),   # pin 15 (4A low) + C6 minus down to the row-19 bar
    ('GND', [(7, 20), (8, 20)]),             # R5 lead to pin 12
    ('GND', [(11, 22), (12, 22)]),           # pin 7 (2A low)
    ('GND', [(3, 21), (4, 21)]),             # C1 minus to the col-4 bus
    ('GND', [(3, 13), (4, 13)]),             # C2 minus to the col-4 bus
    ('+5V', [(11, 23), (11, 26)]),           # pin 8 VCC2 to the end-block rail
    ('MOT1_EN', [(11, 15), (11, 16)]),       # R4 to pin 1
    ('MOT2_EN', [(7, 21), (7, 22), (7, 23), (8, 23)]),# R5 to pin 9
    # local bridges
    ('XIAO_5V', [(0, 0), (3, 0)]),
    ('VJP', [(0, 4), (1, 4)]),
    ('+3V3', [(3, 2), (2, 2)]),
    ('HALL', [(3, 3), (2, 3)]),
    ('IR_PWM', [(3, 5), (2, 5)]),
    ('IR_G', [(2, 6), (1, 6), (1, 9), (2, 9)]),
    ('IR_G', [(2, 9), (3, 9)]),
    ('IR_D', [(2, 10), (0, 10)]),
    ('I2S_BCLK_3V3', [(9, 0), (10, 0)]),
    ('I2S_LRCLK_3V3', [(9, 1), (10, 1)]),
    ('I2S_DOUT_3V3', [(9, 2), (10, 2)]),
    ('MOT1_PWM', [(9, 3), (10, 3)]),
    ('MOT2_PWM', [(9, 4), (10, 4)]),
    ('LED_3V3', [(9, 5), (10, 5)]),
    ('LED_5V', [(9, 10), (10, 10)]),
    ('I2S_LRCLK_5V', [(9, 13), (10, 13)]),
]
TOP = []

# ------------------------------------------------------------------ off-board items (schematic only)
OFFBOARD = [
    ('PS1', 'USB-C power breakout (5.1k CC)', 'Deluminator:USB_C_Power_Breakout', {'1': '+5V', '2': 'GND'}),
    ('U2', 'NS4168 I2S amp module', 'Deluminator:NS4168_Module',
     {'1': 'AMP_DIN', '2': 'AMP_LRCLK', '3': 'AMP_BCLK', '4': '+5V', '5': 'GND', '6': 'SPK+', '7': 'SPK-'}),
    ('LS1', '4R 2-3W speaker', 'Device:Speaker', {'1': 'SPK+', '2': 'SPK-'}),
    ('M1', 'Coin ERM', 'Motor:Motor_DC', {'1': 'MOT1_A', '2': 'MOT1_B'}),
    ('M2', 'Coin ERM', 'Motor:Motor_DC', {'1': 'MOT2_A', '2': 'MOT2_B'}),
    ('MOD1', 'KY-003 Hall (cap sensor)', 'Deluminator:KY003_Module', {'1': 'HALL_EXT', '2': '+5V', '3': 'GND'}),
    ('C5', '100nF at sensor', 'Device:C', {'1': '+5V', '2': 'GND'}),
    ('MOD3', 'IR TX module (option A)', 'Deluminator:IR_TX_Module', {'1': 'IR_G', '2': '+5V', '3': 'GND'}),
    ('D7', 'IR LED 940nm (B)', 'Device:LED', {'1': 'IR_K', '2': '+5V'}),
    ('LED1', 'WS2812B strip x6', 'Deluminator:WS2812_Strip', {'1': 'LED_DIN', '2': '+5V', '3': 'GND'}),
]

# ------------------------------------------------------------------ rev C.1 row changes
# 1. One extra FRONT row: everything moves one row away from the USB end, so row 0 is free for the
#    USB-C power breakout (its GND / VBUS pins land on J10 at (7,0) / (8,0)).
# 2. One extra row after U3's pin row: U3 (a 14-pin IC) sits in a DIP-16 socket at rows 9-16, and the
#    socket's two unused positions (9,16) and (6,16) stay empty.  Everything from the old row 15 up
#    moves a second row.   28 rows -> 30 rows.
def _r(r): return r + 1 if r < 15 else r + 2
def _h(h): return (h[0], _r(h[1]))
for _p in PARTS:
    _p['pins'] = {k: (n, _h(h)) for k, (n, h) in _p['pins'].items()}
BARE[:] = [(n, [_h(h) for h in pts]) for n, pts in BARE]
ROWS = 30
for _p in PARTS:
    if _p['ref'] == 'J10':
        _p['pins'] = {'1': ('+5V', (8, 0)), '2': ('GND', (7, 0))}
        _p['rot'] = 270
        _p['desc'] = 'USB-C breakout GND (7,0) / VBUS (8,0); wired to the buses with insulated wires'

def all_nets():
    s = set()
    for p in PARTS:
        for n, _ in p['pins'].values():
            if n: s.add(n)
    return sorted(s)
