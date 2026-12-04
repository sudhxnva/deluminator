"""Write Deluminator.kicad_sym (custom box symbols)."""
import os
OUT = os.path.join(os.path.dirname(__file__), '..', 'Deluminator.kicad_sym')
G = 2.54

def eff(size=1.27, hide=False, just=''):
    j = f' (justify {just})' if just else ''
    return f'(effects (font (size {size} {size})){j}{" hide" if hide else ""})'

def box(name, ref, desc, left=(), right=(), top=(), bottom=(), width=15.24, fp=''):
    """pins: (number, name, type)"""
    n = max(len(left), len(right), 1)
    h = (n + 1) * G
    y0 = h / 2
    s = f'  (symbol "{name}" (in_bom yes) (on_board yes)\n'
    s += f'    (property "Reference" "{ref}" (at 0 {y0 + 1.27 + (G if top else 0):.2f} 0) {eff()})\n'
    s += f'    (property "Value" "{name}" (at 0 {-y0 - 1.27 - (G if bottom else 0):.2f} 0) {eff()})\n'
    s += f'    (property "Footprint" "{fp}" (at 0 0 0) {eff(hide=True)})\n'
    s += f'    (property "Datasheet" "" (at 0 0 0) {eff(hide=True)})\n'
    s += f'    (property "ki_description" "{desc}" (at 0 0 0) {eff(hide=True)})\n'
    s += f'    (symbol "{name}_0_1"\n      (rectangle (start {-width/2:.2f} {y0:.2f}) (end {width/2:.2f} {-y0:.2f}) (stroke (width 0.254) (type default)) (fill (type background)))\n    )\n'
    s += f'    (symbol "{name}_1_1"\n'
    def pin(num, nm, typ, x, y, ang):
        return (f'      (pin {typ} line (at {x:.2f} {y:.2f} {ang}) (length {G})\n'
                f'        (name "{nm}" {eff()}) (number "{num}" {eff()}))\n')
    for i, (num, nm, typ) in enumerate(left):
        s += pin(num, nm, typ, -width / 2 - G, y0 - G * (i + 1), 0)
    for i, (num, nm, typ) in enumerate(right):
        s += pin(num, nm, typ, width / 2 + G, y0 - G * (i + 1), 180)
    for i, (num, nm, typ) in enumerate(top):
        x = (i - (len(top) - 1) / 2) * G * 2
        s += pin(num, nm, typ, x, y0 + G, 270)
    for i, (num, nm, typ) in enumerate(bottom):
        x = (i - (len(bottom) - 1) / 2) * G * 2
        s += pin(num, nm, typ, x, -y0 - G, 90)
    s += '    )\n  )\n'
    return s

B, PI, PO, PS, IN, OUT_, OC = 'bidirectional', 'power_in', 'power_out', 'passive', 'input', 'output', 'open_collector'
lib = '(kicad_symbol_lib (version 20220914) (generator deluminator_gen)\n'
lib += box('XIAO_ESP32S3', 'U', 'Seeed XIAO ESP32-S3 (D-pin = GPIO: D0=1 D1=2 D2=3 D3=4 D4=5 D5=6 D6=43 D7=44 D8=7 D9=8 D10=9)',
           left=[('14', '5V(VBUS)', PO), ('12', '3V3', PO), ('13', 'GND', PI)],
           right=[('1', 'D0/GPIO1', B), ('2', 'D1/GPIO2', B), ('3', 'D2/GPIO3', B), ('4', 'D3/GPIO4', B),
                  ('5', 'D4/GPIO5', B), ('6', 'D5/GPIO6', B), ('7', 'D6/GPIO43', B), ('8', 'D7/GPIO44', B),
                  ('9', 'D8/GPIO7', B), ('10', 'D9/GPIO8', B), ('11', 'D10/GPIO9', B)],
           width=20.32, fp='Deluminator:XIAO_ESP32S3_THT')
lib += box('74AHCT125_DIP14', 'U', 'Quad buffer, TTL-level inputs, 3-state, active-low OE',
           left=[('2', '1A', IN), ('5', '2A', IN), ('9', '3A', IN), ('12', '4A', IN),
                 ('1', '~{1OE}', IN), ('4', '~{2OE}', IN), ('10', '~{3OE}', IN), ('13', '~{4OE}', IN)],
           right=[('3', '1Y', OUT_), ('6', '2Y', OUT_), ('8', '3Y', OUT_), ('11', '4Y', OUT_)],
           top=[('14', 'VCC', PI)], bottom=[('7', 'GND', PI)], width=12.7, fp='Package_DIP:DIP-14_W7.62mm')
lib += box('L293D_DIP16', 'U', 'L293D dual H-bridge with clamp diodes, 600 mA per channel',
           left=[('2', '1A', IN), ('7', '2A', IN), ('10', '3A', IN), ('15', '4A', IN),
                 ('1', '1,2EN', IN), ('9', '3,4EN', IN)],
           right=[('3', '1Y', OUT_), ('6', '2Y', OUT_), ('11', '3Y', OUT_), ('14', '4Y', OUT_),
                  ('4', 'GND', PI), ('5', 'GND', PI), ('12', 'GND', PI), ('13', 'GND', PI)],
           top=[('16', 'VCC1', PI), ('8', 'VCC2', PI)], width=12.7, fp='Package_DIP:DIP-16_W7.62mm')
lib += box('Q_NPN_EBC_TO92', 'Q', 'NPN 2N3904, TO-92 pin 1 = E, 2 = B, 3 = C',
           left=[('2', 'B', PS)], right=[('3', 'C', PS)], bottom=[('1', 'E', PS)], width=7.62, fp='Package_TO_SOT_THT:TO-92_Inline_Wide')
lib += box('NS4168_Module', 'U', 'nulllab NS4168 I2S amp module, 38.4x22.4 mm. J8 (PH2.0): 1 DIN 2 LRCLK 3 BCLK 4 VCC 5 GND. CTRL fixed on-module by 2.2k/1k divider. OFF-BOARD',
           left=[('1', 'DIN', IN), ('2', 'LRCLK', IN), ('3', 'BCLK', IN), ('4', 'VCC', PI), ('5', 'GND', PI)],
           right=[('6', 'SPK+', PS), ('7', 'SPK-', PS)], width=15.24)
lib += box('USB_C_Power_Breakout', 'PS', 'USB-C sink breakout with 5.1k CC pull-downs (e.g. Adafruit 4090). OFF-BOARD',
           right=[('1', 'VBUS', PO), ('2', 'GND', PS)], width=12.7)
lib += box('KY003_Module', 'MOD', 'KY-003 hall switch module (A3144 + pull-up to VCC + LED). OFF-BOARD',
           left=[('1', 'S', PS), ('2', '+', PS), ('3', '-', PS)], width=12.7)
lib += box('IR_TX_Module', 'MOD', 'DIYables 3-pin IR transmitter module. OFF-BOARD',
           left=[('1', 'DAT', PS), ('2', 'VCC', PS), ('3', 'GND', PS)], width=12.7)
lib += box('WS2812_Strip', 'LED', 'WS2812B strip, 5-6 LEDs. OFF-BOARD',
           left=[('1', 'DIN', PS), ('2', '5V', PS), ('3', 'GND', PS)], width=12.7)
lib += ')\n'
open(OUT, 'w').write(lib)
print('ok')
