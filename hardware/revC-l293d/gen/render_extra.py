"""Cross-section fit check, external peripheral harness diagram, wire tables."""
import math, csv, os, json
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, FancyBboxPatch
from spec import PARTS, BARE, COLS, ROWS, P
from router import route_all, simplify, expand

OUT = os.path.join(os.path.dirname(__file__), '..', 'out')
res = route_all()
WIRES = res['wires']
PADREF = res['pad_ref']

# ---------------------------------------------------------------- mechanical envelope
R_IN = 19.0          # octagonal enclosure: apothem (half of the 38 mm flat-to-flat inner width)
R_ALT = 18.0         # pessimistic case: 36 mm flat-to-flat
DY = -3.0            # board offset along the height axis (negative = toward the solder side)
T = 1.6              # perfboard thickness, board centred on the tube axis
TOP = T / 2
def cx(c): return (c - (COLS - 1) / 2) * P
# (label, x_min, x_max, height above board top)
ENV = [
    ('XIAO on male headers', -8.9, 8.9, 7.0),
    ('74AHCT125 in DIP socket', cx(6) - 1.0, cx(9) + 1.0, 8.0),
    ('C4 220uF 6.3x11 (cols 3.3-5.7)', cx(4.5) - 3.15, cx(4.5) + 3.15, 12.5),
    ('C1/C2 100uF 50V 7.5 dia x 12 (col 3)', cx(3) - 3.75, cx(3) + 3.75, 12.0),
    ('L293D in DIP-16 socket (cols 8-11)', cx(8) - 1.0, cx(11) + 1.0, 8.0),
    ('Q3 2N3904 TO-92, round side outward', cx(2) - 2.48, cx(2) + 1.75, 7.0),
    ('JP1 header + shunt (col 1)', cx(1) - 1.27, cx(1) + 1.27, 8.5),
    ('0204 resistors standing (col 11)', cx(11) - 0.8, cx(11) + 0.8, 6.5),
    ('0204 resistors standing (col 2)', cx(2) - 0.8, cx(2) + 0.8, 6.5),
    ('D3, R11, D5 lying flat (col 0)', cx(0) - 1.35, cx(0) + 1.35, 2.8),
    ('end-block male headers J1-J9, unmated (cols 2-10)', cx(2) - 1.27, cx(10) + 1.27, 8.5),
    ('same with DuPont female plugs seated (about 17 mm)', cx(2) - 1.27, cx(10) + 1.27, 17.0),
]
BOTTOM = 3.0         # solder joints + insulated wires underneath
HALF_W = COLS * P / 2

NORMALS = (-157.5, -112.5, -67.5, -22.5, 22.5, 67.5, 112.5, 157.5)   # board lies along a vertex-to-vertex axis
def oct_margin(x, y, a):
    return min(a - (x * math.cos(math.radians(p)) + y * math.sin(math.radians(p))) for p in NORMALS)
def margin(x0, x1, h, R):
    y = TOP + h + DY if h >= 0 else -T / 2 + h + DY
    return min(oct_margin(x, y, R) for x in (x0, x1))

def cross_section(path):
    fig, ax = plt.subplots(figsize=(7.5, 7.5))
    from matplotlib.patches import Polygon
    def octagon(a): return [(a / math.cos(math.radians(22.5)) * math.cos(math.radians(45 * k)), a / math.cos(math.radians(22.5)) * math.sin(math.radians(45 * k))) for k in range(8)]
    ax.add_patch(Polygon(octagon(R_IN), closed=True, fc='white', ec='black', lw=1.5))
    ax.add_patch(Polygon(octagon(R_ALT), closed=True, fc='none', ec='#c44', lw=0.8, ls=':'))
    ax.add_patch(Rectangle((-HALF_W, -T / 2 + DY), 2 * HALF_W, T, fc='#c7a96b', ec='#6b5a33', lw=1, zorder=3))
    ax.add_patch(Rectangle((-HALF_W + 0.3, -T / 2 - BOTTOM + DY), 2 * HALF_W - 0.6, BOTTOM, fc='#9aa7b8', ec='#555', lw=0.6, alpha=0.6, zorder=2))
    cols = ['#2b5d34', '#333333', '#3b6ea8', '#3b6ea8', '#222222', '#555555', '#111111', '#c9a77c', '#c9a77c', '#d0752b', '#999999', '#999999']
    rows = []
    for (lab, x0, x1, h), c in zip(ENV, cols):
        ax.add_patch(Rectangle((x0, TOP + DY), x1 - x0, h, fc=c, ec='black', lw=0.5, alpha=0.45, zorder=4))
        rows.append((lab, x0, x1, h, margin(x0, x1, h, R_IN), margin(x0, x1, h, R_ALT)))
    # socketed XIAO option
    ax.add_patch(Rectangle((-8.9, TOP + DY), 17.8, 13.0, fc='none', ec='#2b5d34', lw=1.0, ls='--', zorder=5))
    rows.append(('XIAO in female sockets (option)', -8.9, 8.9, 13.0, margin(-8.9, 8.9, 13.0, R_IN), margin(-8.9, 8.9, 13.0, R_ALT)))
    # USB-C port centre (male header option) and typical plug overmold 12.4 x 6.6
    uy = TOP + 2.5 + 1.0 + 1.6
    ax.add_patch(Rectangle((-6.2, uy - 3.3), 12.4, 6.6, fc='none', ec='#d62728', lw=1.2, zorder=6))
    ax.text(0, uy + 3.8, 'USB-C plug overmold\n(typ. 12.4 x 6.6 mm)', ha='center', fontsize=7, color='#d62728')
    bx0, bx1, bh = -HALF_W + 0.3, HALF_W - 0.3, BOTTOM
    rows.append(('solder side (joints + wires)', bx0, bx1, -bh, margin(bx0, bx1, -bh - T / 2 - 0, R_IN) if False else min(oct_margin(x, -T / 2 - bh + DY, R_IN) for x in (bx0, bx1)), min(oct_margin(x, -T / 2 - bh + DY, R_ALT) for x in (bx0, bx1))))
    ax.text(0, -T / 2 - BOTTOM - 1.6, f'solder side: joints + Kynar wires, {BOTTOM:.0f} mm allowance', ha='center', fontsize=7)
    ax.text(0, -21.8, 'Octagonal tube, looking along the axis. Black = 38 mm flat-to-flat inner; red dotted = 36 mm.\n'
            'Board 33.0 mm wide lies corner-to-corner, offset 3 mm toward the solder side.', ha='center', fontsize=7.5)
    ax.set_xlim(-23, 23); ax.set_ylim(-24, 22); ax.set_aspect('equal'); ax.axis('off')
    ax.set_title('Enclosure cross-section - fit check', fontsize=11, weight='bold')
    fig.savefig(path, dpi=170, bbox_inches='tight'); plt.close(fig)
    return rows

# ---------------------------------------------------------------- external harness
PERIPH = [
    ('J5', 'KY-003 Hall\n(near cap hinge)', [('S', '#9467bd', 'S'), ('+5V', '#d62728', '+ (middle)'), ('GND', '#222222', '-')]),
    ('J4', 'IR TX module\n(option A)', [('DAT', '#8c564b', 'DAT'), ('+5V', '#d62728', 'VCC'), ('GND', '#222222', 'GND')]),
    ('J8', 'Bare IR LED\n(option B)', [('K', '#bc8f8f', 'cathode'), ('+5V', '#d62728', 'anode')]),
    ('J2', 'Coin motor 1\n(either way round)', [('A', '#1a7a1a', 'lead 1'), ('B', '#1a7a1a', 'lead 2')]),
    ('J3', 'Coin motor 2\n(either way round)', [('A', '#5f9f2f', 'lead 1'), ('B', '#5f9f2f', 'lead 2')]),
    ('J1', 'WS2812B strip', [('DIN', '#e6b800', 'DIN (arrow)'), ('+5V', '#d62728', '5V'), ('GND', '#222222', 'GND')]),
    ('J9', 'NS4168 module (PH2.0 cable)', [('DIN', '#17becf', '1 DIN'), ('LRC', '#4a90d9', '2 LRCLK'), ('BCK', '#1f77b4', '3 BCLK'),
                                           ('+5V', '#d62728', '4 VCC'), ('GND', '#222222', '5 GND')]),
]

def harness(path):
    fig, ax = plt.subplots(figsize=(11, 7.6))
    # board end strip rows 23..27
    r0 = 25
    ax.add_patch(Rectangle((-0.5, r0 - 0.5), COLS, ROWS - r0, fc='#c7a96b', ec='#6b5a33', lw=1.2))
    pads = {}
    for p in PARTS:
        for num, (n, h) in p['pins'].items():
            if h[1] >= r0:
                pads[h] = (p['ref'], num, n)
    for c in range(COLS):
        for r in range(r0, ROWS):
            used = (c, r) in pads
            ax.add_patch(Circle((c, r), 0.33, fc='#e8e8e8' if used else '#b08d48', ec='black' if used else '#8a6d33', lw=0.6))
        ax.text(c, r0 - 0.95, str(c), ha='center', fontsize=7)
    for r in range(r0, ROWS):
        ax.text(-1.0, r, f'row {r}', ha='right', va='center', fontsize=7)
    ax.text(COLS - 0.2, 27, 'signal row', va='center', fontsize=7); ax.text(COLS - 0.2, 28, '+5V rail', va='center', fontsize=7, color='#d62728')
    ax.text(COLS - 0.2, 29, 'GND rail', va='center', fontsize=7)
    # peripherals above
    slots = {'J8': -1.6, 'J4': 0.9, 'J5': 3.4, 'J2': 5.9, 'J3': 8.4, 'J1': 10.9, 'J9': 15.6}
    for ref, title, wires in PERIPH:
        p = next(q for q in PARTS if q['ref'] == ref)
        bx = slots[ref]; by = 35.0
        hw = 2.4 if ref == 'J9' else 1.1
        ax.add_patch(FancyBboxPatch((bx - hw, by), 2 * hw, 2.0, boxstyle='round,pad=0.05,rounding_size=0.2', fc='#f4f4f4', ec='black'))
        ax.text(bx, by + 2.25, f'{title}', ha='center', va='bottom', fontsize=6.4, weight='bold')
        holes = [h for _, (n, h) in sorted(p['pins'].items())]
        offs = {29: 0.0, 28: 0.5, 27: -0.5, 26: 0.0}
        for i, ((lab, col, ppin), h) in enumerate(zip(wires, holes)):
            span = 3.6 if ref == 'J9' else 1.4
            px = bx - span / 2 + i * (span / max(1, len(wires) - 1)) if len(wires) > 1 else bx
            o = offs[h[1]]
            if ref == 'J9':
                xs = [px, px, h[0] + 0.42, h[0] + 0.42, h[0]]; ys = [by, by - 1.2 - 0.25 * i, 30.4 + 0.25 * i, h[1], h[1]]
            else:
                xs = [px, px, h[0] + o, h[0] + o, h[0]]
                ys = [by, by - 1.2 - 0.5 * i, 30.2 + 0.35 * (len(wires) - i), h[1], h[1]]
            ax.plot(xs, ys, color=col, lw=2.0, solid_joinstyle='round')
            ax.add_patch(Circle((h[0], h[1]), 0.17, fc=col, ec='black', lw=0.5, zorder=5))
            ax.text(px, by + 0.15, ppin, rotation=90, fontsize=5.3, ha='center', va='bottom')
        ax.text(bx + 0.35, by - 0.7, ref, ha='left', fontsize=7.5, weight='bold', color='#7a0000')
    ax.text(-1.5, 41.2, 'External peripheral wiring - end block rows 26-29.  Use J4 OR J8 for IR, not both.', fontsize=9, weight='bold')
    ax.text(-1.5, 40.4, 'Gauges: 24 AWG for LED +5V/GND and amp VCC/GND; 26-28 AWG for motors and the Hall sensor; 28-30 AWG for data.  '
            'Strip 3 mm, insert from the component side,', fontsize=6.6)
    ax.text(-1.5, 39.8, 'solder underneath together with the rail; strain-relieve each cable (hot glue or loop through a spare hole).  '
            'Speaker (24-26 AWG) goes to the amp module\'s own terminal, not to this board.  '
            'Power: USB-C breakout VBUS / GND -> J10 at (3,0) / (4,0) (22 AWG, at the USB end).', fontsize=6.6)
    ax.set_xlim(-3, 18.5); ax.set_ylim(23.6, 42.0); ax.set_aspect('equal'); ax.axis('off')
    fig.savefig(path, dpi=170, bbox_inches='tight'); plt.close(fig)

# ---------------------------------------------------------------- tables
COLOR = {'+5V': 'red', 'GND': 'black', 'I2S': 'blue', 'AMP': 'blue', 'MOT': 'green', 'LED': 'yellow', 'HALL': 'violet',
         'IR': 'white'}
def kynar(net):
    for k, v in COLOR.items():
        if net.startswith(k) or k in net: return v
    return 'white'

def tables():
    def where(h):
        r = PADREF.get(h)
        return f"{r} ({h[0]},{h[1]})" if r else f"bus hole ({h[0]},{h[1]})"
    wrows = []
    for i, w in enumerate(WIRES, 1):
        L = (len(w['path']) - 1) * P / 2
        wrows.append(dict(id=f'W{i}', net=w['net'], frm=where(w['a']), to=where(w['b']), routed_mm=round(L, 1),
                          cut_mm=int(math.ceil((L + 10) / 5) * 5), colour=kynar(w['net']),
                          gauge='24 AWG insulated' if w['net'] in ('+5V', 'GND') else ('26 AWG insulated' if w['net'] in ('MOT1_A', 'MOT1_B', 'MOT2_A', 'MOT2_B') else '30 AWG Kynar'),
                          bends=len(simplify(w['path'])) - 2))
    brows = []
    for i, (net, poly) in enumerate(BARE, 1):
        hs = expand(poly)
        L = (len(hs) - 1) * P
        brows.append(dict(id=f'B{i}', net=net, path=' -> '.join(f'({c},{r})' for c, r in poly),
                          holes=len(hs), length_mm=round(L, 1),
                          kind='bare 22 AWG tinned' if net in ('+5V', 'GND') and len(hs) > 3 else 'solder trail / bent lead'))
    with open(os.path.join(OUT, 'wire_list.csv'), 'w', newline='') as f:
        wr = csv.DictWriter(f, fieldnames=list(wrows[0].keys())); wr.writeheader(); wr.writerows(wrows)
    with open(os.path.join(OUT, 'bare_wire_list.csv'), 'w', newline='') as f:
        wr = csv.DictWriter(f, fieldnames=list(brows[0].keys())); wr.writeheader(); wr.writerows(brows)
    return wrows, brows

if __name__ == '__main__':
    rows = cross_section(os.path.join(OUT, 'cross_section.png'))
    harness(os.path.join(OUT, 'external_wiring.png'))
    w, b = tables()
    json.dump(dict(env=rows, wires=w, bare=b), open(os.path.join(OUT, 'tables.json'), 'w'), indent=1)
    for r in rows: print(f'{r[0]:38s} x {r[1]:6.1f}..{r[2]:6.1f}  h {r[3]:5.1f}  margin@38 {r[4]:5.2f}  @36 {r[5]:5.2f}')
    print(len(w), 'wires', len(b), 'bare')
