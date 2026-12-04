"""BOM grouped by value/footprint, generated from spec.py (+ off-board and consumables)."""
import csv, os
from spec import PARTS, OFFBOARD

OUT = os.path.join(os.path.dirname(__file__), '..', 'out', 'bom.csv')
groups = {}
for p in PARTS:
    if p['ref'].startswith('J') and p['ref'] != 'JP1':
        continue                                   # wire pads, no part fitted
    k = (p['value'], p.get('mpn', ''))
    groups.setdefault(k, []).append(p)

def refkey(r):
    import re
    m = re.match(r'([A-Z]+)(\d+)', r); return (m.group(1), int(m.group(2)))

rows = []
for (val, mpn), ps in sorted(groups.items(), key=lambda kv: refkey(kv[1][0]['ref'])):
    refs = ', '.join(sorted((p['ref'] for p in ps), key=refkey))
    fp = ' / '.join(sorted({p['fp'].split(':')[1] for p in ps}))
    rows.append(dict(where='on board', refs=refs, qty=len(ps), value=val, package=fp, mpn=mpn,
                     note=ps[0]['desc']))
EXTRA_ON = [
    ('on board', 'U3', 1, 'DIP-16 socket', 'DIP-16 7.62 mm', '', 'holds the 14-pin 74AHCT125 at rows 9-15; socket pins 8 and 9 (row 16) stay empty'),
    ('on board', 'U4', 1, 'DIP-16 socket', 'DIP-16 7.62 mm', '', 'socket the L293D (it was mis-seated on the bench once)'),
    ('on board', 'JP1', 1, 'jumper shunt 2.54 mm', '', '', 'fitted = XIAO powered from the bank'),
    ('on board', '-', 1, 'perfboard 2.54 mm', '13 x 28 holes (33.0 x 71.1 mm)', '', 'cut from a larger board; FR4 preferred'),
]
OFF = {
    'PS1': ('USB-C power breakout (6 through-hole pads: CC2 D+ D- CC1 GND VBUS)', 'Zelphvt 16P, or Adafruit 4090', 'VBUS/GND to J10 (3,0)/(4,0). Its CC resistors read 221 (220 ohm) in the listing photo: measure CC1/CC2 to GND, and fit 5.1k if they are not 5.1k, or a USB-C bank will not supply 5 V'),
    'U2': ('NS4168 I2S amplifier module', 'nulllab i2s_audio_amplifier_module', '38.4 x 22.4 mm, two mounting holes 16 mm apart; use its 5-pin PH2.0 cable'),
    'LS1': ('speaker 4 ohm 2-3 W', '', 'wired to the module\'s own SPK terminal'),
    'M1': ('coin ERM motor', '', 'across L293D Y pair, ~3.8 V; direction fixed, swap leads to reverse'), 'M2': ('coin ERM motor', '', ''),
    'MOD1': ('KY-003 Hall module (A3144)', '', '+ neodymium magnet glued in the hinged cap'),
    'C5': ('100nF X7R', '', 'solder across + and - at the Hall module'),
    'MOD3': ('3-pin IR transmitter module (option A)', 'DIYables IR TX', 'fit MOD3 or D7, not both'),
    'D7': ('940 nm IR LED 5 mm (option B)', 'e.g. TSAL6200', 'with R11 47R -> about 70 mA peak'),
    'LED1': ('WS2812B strip, 6 LEDs', '', ''),
}
for ref, val, sym, pins in OFFBOARD:
    v, mpn, note = OFF[ref]
    rows.append(dict(where='off board', refs=ref, qty=1, value=v, package='', mpn=mpn, note=note))
WIRE = [
    ('wire', '-', '10 cm', '22 AWG stranded silicone, red + black', '', '', 'PS1 -> J10 (power in)'),
    ('wire', '-', '30 cm', '22 AWG bare tinned copper', '', '', '+5V / GND buses and rails'),
    ('wire', '-', '2 x 10 cm', '24 AWG insulated', '', '', 'W1, W2 (+5V jumpers); LED +5V/GND'),
    ('wire', '-', '1 m', '30 AWG Kynar, 4 colours', '', '', 'signal wires W3-W18 (see wire_list.csv)'),
    ('wire', '-', '1 m', '26-28 AWG stranded silicone', '', '', 'motors, Hall sensor, IR, LED data'),
]
for w in WIRE:
    rows.append(dict(zip(['where', 'refs', 'qty', 'value', 'package', 'mpn', 'note'], w)))
for e in EXTRA_ON:
    rows.insert(len([r for r in rows if r['where'] == 'on board']), dict(zip(['where', 'refs', 'qty', 'value', 'package', 'mpn', 'note'], e)))
with open(OUT, 'w', newline='') as f:
    w = csv.DictWriter(f, fieldnames=['where', 'refs', 'qty', 'value', 'package', 'mpn', 'note'])
    w.writeheader(); w.writerows(rows)
for r in rows:
    print(f"{r['where']:9s} {r['refs']:32s} {str(r['qty']):9s} {r['value']:40s} {r['mpn']}")
