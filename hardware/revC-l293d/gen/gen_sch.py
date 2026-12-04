"""Generate Deluminator.kicad_sch (KiCad 7 format) from spec.py using net labels."""
import os, uuid, copy
from spec import PARTS, OFFBOARD
from sexp import lib_symbol, pins_of, dump, unq

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
CUSTOM = os.path.join(PROJ, 'Deluminator.kicad_sym')
ROOT = str(uuid.uuid4())
U = lambda: str(uuid.uuid4())
POWER = {'+5V': 'power:+5V', 'GND': 'power:GND', '+3V3': 'power:+3V3'}

# ---------------------------------------------------------------- placement on an A3 sheet (mm)
POS = {
    # power entry
    'PS1': (33.02, 58.42), 'J10': (78.74, 58.42), 'C4': (99.06, 60.96), 'JP1': (124.46, 58.42), 'D3': (152.4, 58.42),
    'C3': (187.96, 68.58),
    # MCU
    'U1': (68.58, 119.38),
    # level shifter, pull-downs, series R
    'U3': (175.26, 99.06),
    'R17': (124.46, 147.32), 'R15': (134.62, 147.32), 'R16': (144.78, 147.32), 'R14': (154.94, 147.32),
    'R20': (226.06, 86.36), 'R19': (226.06, 99.06), 'R18': (226.06, 111.76), 'R10': (226.06, 134.62),
    # amplifier (off-board module) + LED strip
    'C2': (256.54, 78.74), 'J9': (271.78, 101.6), 'U2': (320.04, 101.6), 'LS1': (363.22, 99.06),
    'C1': (246.38, 142.24), 'J1': (271.78, 137.16), 'LED1': (309.88, 137.16),
    # motors
    'R1': (40.64, 193.04), 'R4': (60.96, 205.74), 'U4': (88.9, 215.9), 'C6': (111.76, 200.66), 'J2': (119.38, 182.88), 'M1': (142.24, 182.88),
    'R2': (40.64, 246.38), 'R5': (60.96, 259.08), 'J3': (119.38, 231.14), 'M2': (142.24, 231.14),
    # IR
    'R3': (172.72, 218.44), 'R6': (187.96, 231.14), 'Q3': (203.2, 218.44), 'R11': (205.74, 193.04),
    'J8': (233.68, 190.5), 'D7': (259.08, 187.96), 'J4': (233.68, 236.22), 'MOD3': (269.24, 236.22),
    # hall
    'R8': (297.18, 182.88), 'D5': (314.96, 195.58), 'J5': (353.06, 198.12), 'MOD1': (391.16, 198.12), 'C5': (370.84, 228.6),
}
ROT = {'D1': 270, 'D2': 270, 'D5': 180, 'D3': 180, 'D7': 90, 'C2': 0, 'C1': 0, 'C3': 0, 'C4': 0, 'C5': 0,
       'R10': 270, 'R18': 270, 'R19': 270, 'R20': 270, 'R1': 270, 'R2': 270, 'R3': 270, 'R11': 0,
       'R6': 180, 'R4': 180, 'R5': 180, 'R8': 0, 'R14': 180, 'R15': 180, 'R16': 180, 'R17': 180, 'JP1': 0}

TEXT = [
    (25.4, 22.86, 2.5, 'DELUMINATOR WAND - CONTROL BOARD rev C (L293D) (perfboard, hand wired)'),
    (25.4, 30.48, 1.5, 'POWER: one USB power bank -> USB-C power breakout (PS1) -> J10 -> +5V bus. Peripheral current never passes through the XIAO.'),
    (25.4, 35.56, 1.5, 'XIAO is fed from the bus via JP1 + D3 (Schottky). Pull JP1 when the XIAO USB-C is on a PC; D3 stops PC VBUS from reaching the bus.'),
    (25.4, 40.64, 1.5, 'Off-board items (PS1, U2, LS1, M1, M2, MOD1, C5, MOD3, D7, LED1) carry Exclude-from-board.'),
    (124.46, 45.72, 1.5, 'LEVEL SHIFT: NS4168 and WS2812B need V_IH = 0.7*VDD (3.5 V at 5 V); 74AHCT125 (V_IH = 2.0 V) restores 5 V logic.'),
    (124.46, 50.8, 1.5, 'R14-R17 hold every buffer input low while the ESP32 is in reset (no floating inputs; GPIO3 is a strapping pin).'),
    (233.68, 119.38, 1.5, 'NS4168 module: CTRL is fixed on the module (2.2k/1k = 0.31*VCC): right channel only while VCC >= 4.8 V.'),
    (233.68, 124.46, 1.5, 'Firmware: write the same mono sample into BOTH I2S slots, so the channel selection never matters.'),
    (25.4, 157.48, 1.8, 'COIN MOTORS - L293D (U4), fixed direction: 1A/3A high, 2A/4A low, PWM on EN1,2 / EN3,4'),
    (25.4, 162.56, 1.5, '100R series + 100k pull-down on each enable; internal clamp diodes; motor sees about 3.8 V from 5.2 V.'),
    (25.4, 167.64, 1.5, 'Bench: 50 % duty is the only verified value. VCC1 and VCC2 both on +5V, common ground.'),
    (157.48, 167.64, 1.8, 'IR TX - J4 (3-pin module, A) OR J8 (bare 940 nm LED, about 70 mA, B)'),
    (281.94, 157.48, 1.8, 'HALL - cap open/closed (one sensor, D10/GPIO9)'),
    (281.94, 162.56, 1.5, 'KY-003 (A3144, rated 4.5-24 V) runs from +5V; BAT43 keeps its 5 V'),
    (281.94, 167.64, 1.5, 'pull-up off the 3.3 V GPIO. LOW = magnet present = cap closed.'),
]

lib_cache = {}
def libsym(lib_id):
    if lib_id not in lib_cache:
        s = copy.deepcopy(lib_symbol(lib_id, CUSTOM))
        s[1] = f'"{lib_id}"'
        lib_cache[lib_id] = s
    return lib_cache[lib_id]

out_items = []
def eff(size=1.27, hide=False, just=None):
    e = ['effects', ['font', ['size', str(size), str(size)]]]
    if just: e.append(['justify'] + just)
    if hide: e.append('hide')
    return e

def at(x, y, a=0): return ['at', f'{x:.2f}', f'{y:.2f}', str(a)]

def xf(px, py, rot):
    """symbol coords (y up) -> sheet offset (y down), with CCW rotation"""
    x, y = px, -py
    if rot == 90: x, y = y, -x
    elif rot == 180: x, y = -x, -y
    elif rot == 270: x, y = -y, x
    return x, y

def stub_dir(angle, rot):
    # pin angle points from connection point toward the body; stub goes the other way
    d = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[int(angle) % 360]
    return xf(d[0], -d[1], rot)

def add_symbol(ref, lib_id, x, y, rot, value, fp, on_board=True, in_bom=True, extra=(), refpos=None):
    sym = libsym(lib_id)
    pins = pins_of(sym)
    pw = [(x + xf(px, py, rot)[0], y + xf(px, py, rot)[1]) for px, py, *_ in pins.values()]
    xs = [p[0] for p in pw]; ys = [p[1] for p in pw]
    boxy = lib_id.split(':')[0] in ('Deluminator',)
    if ref.startswith('#'):
        rp, vp, rj, hide_ref = (x, y), refpos, None, True
    elif boxy:
        rp, vp, rj, hide_ref = (x, min(ys) - 3.81), (x, max(ys) + 3.81), None, False
    elif len(set(round(v, 2) for v in ys)) == 1 and len(pins) == 2:      # horizontal 2-pin part
        rp, vp, rj, hide_ref = (x, y - 3.175), (x, y + 3.175), None, False
    else:
        rx = max(xs + [x]) + 3.81
        rp, vp, rj, hide_ref = (rx, y - 1.27), (rx, y + 1.27), ['left'], False
    it = ['symbol', ['lib_id', f'"{lib_id}"'], at(x, y, rot), ['unit', '1'],
          ['in_bom', 'yes' if in_bom else 'no'], ['on_board', 'yes' if on_board else 'no'], ['dnp', 'no'],
          ['uuid', U()],
          ['property', '"Reference"', f'"{ref}"', at(*rp, 0), eff(just=rj, hide=hide_ref)],
          ['property', '"Value"', f'"{value}"', at(*(vp[:2] if vp else (x, y)), (rot if ref.startswith('#') else 0)), eff(just=(vp[2] if vp and len(vp) > 2 else None))],
          ['property', '"Footprint"', f'"{fp}"', at(x, y, 0), eff(hide=True)],
          ['property', '"Datasheet"', '""', at(x, y, 0), eff(hide=True)]]
    for k, v in extra:
        it.append(['property', f'"{k}"', f'"{v}"', at(x, y, 0), eff(hide=True)])
    for num in pins:
        it.append(['pin', f'"{num}"', ['uuid', U()]])
    it.append(['instances', ['project', '"Deluminator"', ['path', f'"/{ROOT}"', ['reference', f'"{ref}"'], ['unit', '1']]]])
    out_items.append(it)
    world = {}
    for num, (px, py, ang, ln, nm) in pins.items():
        ox, oy = xf(px, py, rot)
        world[num] = (x + ox, y + oy, stub_dir(ang, rot))
    return world

pwr_n = [0]
def power_sym(net, x, y, d):
    lib = POWER[net]
    if net == 'GND':
        rot = {(0, 1): 0, (1, 0): 90, (0, -1): 180, (-1, 0): 270}[d]
    else:
        rot = {(0, -1): 0, (-1, 0): 90, (0, 1): 180, (1, 0): 270}[d]
    pwr_n[0] += 1
    dx, dy = d
    if dx == 0:
        vp = (x, y + dy * 4.6)
    else:
        vp = (x + dx * 3.3, y, ['right'] if dx > 0 else ['left'])
    add_symbol(f'#PWR{pwr_n[0]:03d}', lib, x, y, rot, net, '', on_board=True, in_bom=False, refpos=vp)

def connect(world, pinnets):
    # chain consecutive side pins of the same power net: wire their stub ends together, one symbol at the end
    skip = set()
    side = {}
    for num, net in pinnets.items():
        x, y, (dx, dy) = world[num]
        if net in POWER and round(dy) == 0:
            side.setdefault((net, round(dx), round(x, 2)), []).append((y, num))
    for (net, dx, x), lst in side.items():
        lst.sort()
        run = [lst[0]]
        def flush(run):
            if len(run) < 2: return
            ex = x + dx * 2.54
            ys_ = [r[0] for r in run]
            others = [world[n][1] for n in world if pinnets.get(n) != net and abs(world[n][0] - x) < 0.01 and min(ys_) < world[n][1] < max(ys_)]
            if others: return
            for yy, n in run:
                out_items.append(['wire', ['pts', ['xy', f'{x:.2f}', f'{yy:.2f}'], ['xy', f'{ex:.2f}', f'{yy:.2f}']],
                                  ['stroke', ['width', '0'], ['type', 'default']], ['uuid', U()]])
                skip.add(n)
            for ya, yb in zip(ys_, ys_[1:]):
                out_items.append(['wire', ['pts', ['xy', f'{ex:.2f}', f'{ya:.2f}'], ['xy', f'{ex:.2f}', f'{yb:.2f}']],
                                  ['stroke', ['width', '0'], ['type', 'default']], ['uuid', U()]])
            for yy in ys_[1:-1]:
                out_items.append(['junction', ['at', f'{ex:.2f}', f'{yy:.2f}'], ['diameter', '0'], ['color', '0', '0', '0', '0'], ['uuid', U()]])
            if net == 'GND':
                ey = max(ys_); out_items.append(['wire', ['pts', ['xy', f'{ex:.2f}', f'{ey:.2f}'], ['xy', f'{ex:.2f}', f'{ey+2.54:.2f}']], ['stroke', ['width', '0'], ['type', 'default']], ['uuid', U()]])
                out_items.append(['junction', ['at', f'{ex:.2f}', f'{ey:.2f}'], ['diameter', '0'], ['color', '0', '0', '0', '0'], ['uuid', U()]])
                power_sym(net, ex, ey + 2.54, (0, 1))
            else:
                ey = min(ys_); out_items.append(['wire', ['pts', ['xy', f'{ex:.2f}', f'{ey:.2f}'], ['xy', f'{ex:.2f}', f'{ey-2.54:.2f}']], ['stroke', ['width', '0'], ['type', 'default']], ['uuid', U()]])
                out_items.append(['junction', ['at', f'{ex:.2f}', f'{ey:.2f}'], ['diameter', '0'], ['color', '0', '0', '0', '0'], ['uuid', U()]])
                power_sym(net, ex, ey - 2.54, (0, -1))
        for item in lst[1:]:
            if abs(item[0] - run[-1][0] - 2.54) < 0.01: run.append(item)
            else: flush(run); run = [item]
        flush(run)
    for num, net in pinnets.items():
        if num in skip: continue
        x, y, (dx, dy) = world[num]
        dx, dy = round(dx), round(dy)
        if net is None:
            out_items.append(['no_connect', at(x, y)[0:3], ['uuid', U()]]); continue
        ex, ey = x + dx * 2.54, y + dy * 2.54
        out_items.append(['wire', ['pts', ['xy', f'{x:.2f}', f'{y:.2f}'], ['xy', f'{ex:.2f}', f'{ey:.2f}']],
                          ['stroke', ['width', '0'], ['type', 'default']], ['uuid', U()]])
        if net in POWER:
            power_sym(net, ex, ey, (dx, dy))
        else:
            ang = {(-1, 0): 180, (1, 0): 0, (0, 1): 270, (0, -1): 90}[(dx, dy)]
            just = 'right' if ang in (180, 270) else 'left'
            out_items.append(['label', f'"{net}"', at(ex, ey, ang), ['fields_autoplaced'],
                              eff(just=[just, 'bottom']), ['uuid', U()]])

for p in PARTS:
    x, y = POS[p['ref']]
    w = add_symbol(p['ref'], p['sym'], x, y, ROT.get(p['ref'], 0), p['value'], p['fp'],
                   extra=[('MPN', p.get('mpn', '')), ('Note', p.get('desc', ''))])
    connect(w, {k: v[0] for k, v in p['pins'].items()})
for ref, value, sym, pins in OFFBOARD:
    x, y = POS[ref]
    w = add_symbol(ref, sym, x, y, ROT.get(ref, 0), value, '', on_board=False, in_bom=True,
                   extra=[('Note', 'OFF-BOARD, wired to the perfboard pads')])
    connect(w, pins)
# PWR_FLAG on GND (+5V is sourced by PS1 VBUS, +3V3 by the XIAO regulator)
add_symbol('#FLG01', 'power:PWR_FLAG', 25.4, 76.2, 0, 'PWR_FLAG', '', in_bom=False)
power_sym('GND', 25.4, 76.2, (0, 1))
for x, y, sz, t in TEXT:
    out_items.append(['text', f'"{t}"', at(x, y, 0), eff(size=sz, just=['left', 'bottom']), ['uuid', U()]])

doc = ['kicad_sch', ['version', '20230121'], ['generator', 'eeschema'], ['uuid', ROOT], ['paper', '"A3"'],
       ['title_block', ['title', '"Deluminator wand - control board"'], ['date', '"2026-11-26"'], ['rev', '"B"'],
        ['comment', '1', '"Perfboard 13 x 28 holes (33 x 71 mm), XIAO ESP32-S3, rev C (L293D)"'],
        ['comment', '2', '"Generated from gen/spec.py - edit spec and regenerate, or edit here"']],
       ['lib_symbols'] + list(lib_cache.values())] + out_items + \
      [['sheet_instances', ['path', '"/"', ['page', '"1"']]]]
open(os.path.join(PROJ, 'Deluminator.kicad_sch'), 'w').write(dump(doc) + '\n')
print('symbols', sum(1 for i in out_items if i[0] == 'symbol'))
