"""Render top (component side) and bottom (solder side, mirrored) perfboard diagrams."""
import sys, json, math
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, FancyBboxPatch, Polygon
from spec import PARTS, BARE, TOP, COLS, ROWS
from router import route_all, simplify

res = route_all()
WIRES = res['wires']
PADNET = res['pad_net']

NET_COLOR = {
    '+5V': '#d62728', 'GND': '#222222', '+3V3': '#ff7f0e', 'XIAO_5V': '#e8590c', 'VJP': '#e8590c',
    'I2S_BCLK_3V3': '#1f77b4', 'I2S_LRCLK_3V3': '#4a90d9', 'I2S_DOUT_3V3': '#17becf',
    'I2S_BCLK_5V': '#1f77b4', 'I2S_LRCLK_5V': '#4a90d9', 'I2S_DOUT_5V': '#17becf',
    'AMP_BCLK': '#1f77b4', 'AMP_LRCLK': '#4a90d9', 'AMP_DIN': '#17becf',
    'MOT1_PWM': '#2ca02c', 'MOT2_PWM': '#7fbf3f', 'MOT1_G': '#2ca02c', 'MOT2_G': '#7fbf3f',
    'MOT1_A': '#1a7a1a', 'MOT1_B': '#1a7a1a', 'MOT2_A': '#5f9f2f', 'MOT2_B': '#5f9f2f', 'MOT1_EN': '#2ca02c', 'MOT2_EN': '#7fbf3f',
    'LED_3V3': '#e6b800', 'LED_5V': '#e6b800', 'LED_DIN': '#e6b800',
    'HALL': '#9467bd', 'HALL_EXT': '#9467bd',
    'IR_PWM': '#8c564b', 'IR_G': '#8c564b', 'IR_D': '#a0522d', 'IR_K': '#bc8f8f',
}
def ncol(n): return NET_COLOR.get(n, '#888888')

# physical body outlines in grid units (approximate, for the drawings)
def bodies(p):
    ref = p['ref']; pins = p['pins']
    holes = [h for _, h in pins.values()]
    cs = [h[0] for h in holes]; rs = [h[1] for h in holes]
    fp = p['fp']
    if ref == 'U1':
        return [('rect', 3 - 0.5 - 0.0, -0.13, 7.0, 8.27, '#2b5d34', 'XIAO\nESP32-S3'),
                ('rect', 6 - 1.76, -0.65, 3.52, 2.9, '#b8b8b8', 'USB-C')]
    if ref == 'U3':
        return [('rect', 5.85, 8.55, 3.3, 8.0, '#8a8a8a', ''), ('rect', 6.35, 8.6, 2.3, 6.8, '#333333', '74AHCT\n125')]
    if ref == 'U4':
        return [('rect', 8.35, 17.6, 2.3, 7.8, '#333333', 'L293D')]
    if ref == 'J10':
        return []
    if ref == 'JP1':
        return [('rect', cs[0] - 0.5, min(rs) - 0.5, 1.0, 2.0, '#222222', 'JP1')]
    if 'TO-92' in fp:
        c = cs[0]; r0, r1 = min(rs), max(rs)
        side = 1 if p['rot'] == 270 else -1
        return [('to92', c, (r0 + r1) / 2, side, '#444444', ref)]
    if 'CP_Radial' in fp:
        rad = 1.5 if 'D8.0' in fp else 1.24 if 'D6.3' in fp else 0.98
        return [('circ', (cs[0] + cs[1]) / 2, rs[0], rad, '#3b6ea8', ref)]
    if 'C_Disc' in fp and cs[0] == cs[1]:
        return [('rect', cs[0] - 0.32, min(rs) - 0.1, 0.64, abs(rs[1] - rs[0]) + 0.2, '#d9a441', ref)]
    if 'C_Disc' in fp:
        return [('rect', min(cs) - 0.1, rs[0] - 0.32, abs(cs[1] - cs[0]) + 0.2, 0.64, '#d9a441', ref)]
    if 'Horizontal' in fp:
        L, D = (2.05, 1.06) if 'DO-41' in fp else (1.57, 0.75) if 'DO-35' in fp else (2.48, 0.98)
        fc = '#c9a77c' if 'Resistor' in fp else ('#333333' if 'DO-41' in fp else '#d0752b')
        c0, c1, r0_, r1_ = min(cs), max(cs), min(rs), max(rs)
        if c0 == c1:
            m = (r0_ + r1_) / 2
            return [('rect', c0 - D / 2, m - L / 2, D, L, fc, ref)]
        m = (c0 + c1) / 2
        return [('rect', m - L / 2, r0_ - D / 2, L, D, fc, ref)]
    if 'Resistor' in fp:
        big = 'DIN0207' in fp
        return [('circ', cs[0], rs[0], 0.49 if big else 0.32, '#c9a77c', ref)]
    if 'Diode' in fp:
        k = '1' if 'AnodeUp' in fp else '2'
        h = pins[k][1]
        return [('circ', h[0], h[1], 0.53 if 'DO-41' in fp else 0.38, '#333333' if 'DO-41' in fp else '#d0752b', ref)]
    return []

def draw_board(ax, mirror):
    X = (lambda c: (COLS - 1) - c) if mirror else (lambda c: c)
    ax.add_patch(Rectangle((-0.5, -0.5), COLS, ROWS, fc='#c7a96b' if not mirror else '#d9c08f',
                           ec='#6b5a33', lw=1.5, zorder=0))
    for c in range(COLS):
        for r in range(ROWS):
            ax.add_patch(Circle((X(c), r), 0.36, fc='#b08d48', ec='#8a6d33', lw=0.4, zorder=1))
            ax.add_patch(Circle((X(c), r), 0.14, fc='#2a2a2a', ec='none', zorder=1))
    for c in range(COLS):
        ax.text(X(c), -1.05, str(c), ha='center', va='center', fontsize=6.5, color='#333')
        ax.text(X(c), ROWS - 0.05, str(c), ha='center', va='center', fontsize=6.5, color='#333')
    for r in range(ROWS):
        ax.text(-1.05 if not mirror else COLS - 0.0 + 0.05, r, str(r), ha='center', va='center', fontsize=6.5, color='#333')
        ax.text(COLS - 0.0 + 0.05 if not mirror else -1.05, r, str(r), ha='center', va='center', fontsize=6.5, color='#333')
    return X

def poly(ax, pts, X, color, lw, z, ls='-', alpha=1.0):
    xs = [X(p[0]) for p in pts]; ys = [p[1] for p in pts]
    ax.plot(xs, ys, color=color, lw=lw, solid_capstyle='round', solid_joinstyle='round', zorder=z, ls=ls, alpha=alpha)

def top_view(path):
    fig, ax = plt.subplots(figsize=(8.2, 17.5))
    X = draw_board(ax, False)
    for p in PARTS:
        for b in bodies(p):
            if b[0] == 'rect':
                _, x, y, w, h, fc, lab = b
                ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle='round,pad=0.02,rounding_size=0.15',
                                            fc=fc, ec='black', lw=0.8, alpha=0.82, zorder=4))
                ax.text(x + w / 2, y + h / 2, lab, ha='center', va='center', color='white' if w > 1 else 'black',
                        fontsize=8 if w > 1 else 5.5, weight='bold', zorder=5, rotation=90 if h > 2 * w and w < 1 else 0)
            elif b[0] == 'circ':
                _, x, y, rad, fc, lab = b
                ax.add_patch(Circle((x, y), rad, fc=fc, ec='black', lw=0.7, zorder=6))
                if rad > 0.8 or (lab.startswith('D') and rad > 0.5):
                    ax.text(x, y - 0.55, lab, ha='center', va='center', fontsize=6.5, weight='bold', color='white', zorder=9)
                else:
                    ax.text(x + 0.3, y + 0.3, lab, ha='left', va='bottom', fontsize=6, weight='bold', zorder=11,
                            bbox=dict(boxstyle='round,pad=0.08', fc='#fff8e0', ec='#777', lw=0.4))
            elif b[0] == 'to92':
                _, c, rm, side, fc, lab = b
                arc = [(c + side * (-0.69 + 1.65 * math.cos(a)), rm + 1.3 * math.sin(a)) for a in
                       [math.pi / 2 - i * math.pi / 30 for i in range(31)]]
                ax.add_patch(Polygon([(c - 0.69 * side, rm + 1.3)] + arc + [(c - 0.69 * side, rm - 1.3)],
                                     closed=True, fc=fc, ec='black', lw=0.7, alpha=0.9, zorder=6))
                ax.text(c + side * 0.25, rm, lab, ha='center', va='center', color='white', fontsize=6, weight='bold', rotation=90, zorder=7)
        # pins
        for num, (n, h) in p['pins'].items():
            ax.add_patch(Circle((X(h[0]), h[1]), 0.22, fc='#e8e8e8', ec='black', lw=0.5, zorder=8))
    for net, pts in TOP:
        poly(ax, pts, X, ncol(net), 3.2, 9)
    # connector labels
    for p in PARTS:
        if p['ref'].startswith('J') and p['ref'] not in ('J9', 'J10', 'JP1'):
            c, r = p['pins']['1'][1]
            lab = f"{p['ref']}\n{p['value']}"
            ax.text(X(c), ROWS + 0.75, lab, ha='center', va='bottom', fontsize=5.8, rotation=90, weight='bold')
    ax.text(7, 25.55, 'J9 AMP  (DIN LRC BCK +5V GND)', ha='center', va='center', fontsize=5.6, weight='bold',
            zorder=12, bbox=dict(boxstyle='round,pad=0.12', fc='#fff8e0', ec='#777', lw=0.4))
    ax.annotate('J10 = USB-C breakout power pads:\nGND (7,0) / VBUS (8,0) in the new front row 0', xy=(7.5, 0), xytext=(-1.7, -6.3),
                fontsize=5.6, color='#a00', ha='left', va='top', arrowprops=dict(arrowstyle='->', color='#a00', lw=0.7), zorder=12)
    # USB-C power breakout (optional, soldered at row 0 or wired): pins at row 0, body hangs off the front edge
    ax.add_patch(Rectangle((1.15, -4.55), 8.7, 4.95, fc='none', ec='#a00', lw=1.0, ls='--', zorder=3))
    ax.add_patch(Rectangle((3.6, -5.3), 3.3, 0.8, fc='none', ec='#a00', lw=1.0, ls='--', zorder=3))
    ax.text(5.5, -2.4, 'USB-C power breakout (outline, optional)\npins CC2 D+ D- CC1 GND VBUS at (3..8, 0)\n(GND (7,0), VBUS (8,0)) - port faces the front', ha='center', va='center', fontsize=6, color='#a00', zorder=12)
    ax.text(7.5, 16.2, 'socket pins 8, 9 (row 16) empty', ha='left', va='center', fontsize=5.2, color='#555', zorder=12)
    # pin names for the modules / IC
    names = {'U1': ['D0','D1','D2','D3','D4','D5','D6','D7','D8','D9','D10','3V3','GND','5V'],
             'U4': ['EN12','1A','1Y','GND','GND','2Y','2A','VCC2','EN34','3A','3Y','GND','GND','4Y','4A','VCC1'],
             'U3': ['1OE','1A','1Y','2OE','2A','2Y','GND','3Y','3A','3OE','4Y','4A','4OE','VCC']}
    for p in PARTS:
        if p['ref'] in names:
            for num, (n, h) in p['pins'].items():
                nm = names[p['ref']][int(num) - 1]
                if p['ref'] == 'U1':
                    dx = 0.42 if h[0] == 3 else -0.42
                    ha = 'left' if h[0] == 3 else 'right'
                elif p['ref'] == 'U3':
                    dx = 0.36 if h[0] == 6 else -0.36
                    ha = 'left' if h[0] == 6 else 'right'
                elif p['ref'] == 'U4':
                    dx = 0.36 if h[0] == 8 else -0.36
                    ha = 'left' if h[0] == 8 else 'right'
                else:
                    dx, ha = 0, 'center'
                dy = 0
                ax.text(h[0] + dx, h[1] + dy, nm, fontsize=5.2, color='white', ha=ha, va='center', zorder=10, weight='bold')
        if p['ref'].startswith('J'):
            pn = {'HALL_EXT': 'S', '+5V': '+5V', 'GND': 'GND', 'IR_G': 'DAT', 'IR_K': 'K', 'VJP': '',
                  'LED_DIN': 'DIN', 'MOT1_A': 'A', 'MOT1_B': 'B', 'MOT2_A': 'A', 'MOT2_B': 'B', 'AMP_DIN': 'DIN', 'AMP_LRCLK': 'LRC', 'AMP_BCLK': 'BCK'}
            if p['ref'] in ('J10', 'JP1'): pn = {}
            for num, (n, h) in p['pins'].items():
                ax.text(h[0], h[1] - 0.47, pn.get(n, n), fontsize=4.3, ha='center', va='center', zorder=10, color='#7a0000')
    ax.text(8.2, -2.0, 'USB-C end  (bottom of wand)', ha='center', fontsize=9, weight='bold')
    ax.text(-1.6, ROWS + 3.9, 'Wire pads: off-board wires enter from this side and are soldered underneath.\n'
            'End block uses cols 2-10 only (plugs up to 17 mm fit there). Row 27 = signal, 28 = +5V rail, 29 = GND rail;\n'
            'J9 (amp) on row 26; motors J2/J3 are horizontal pairs on row 27. Row 0 is the free front row.', fontsize=6.2, va='top')
    ax.set_title('Rev C (L293D) - top (component) side placement', fontsize=11, weight='bold')
    ax.set_xlim(-1.8, COLS + 0.8); ax.set_ylim(-8.0, ROWS + 4.2)
    ax.set_aspect('equal'); ax.axis('off')
    fig.savefig(path, dpi=170, bbox_inches='tight'); plt.close(fig)

def bottom_view(path):
    fig, ax = plt.subplots(figsize=(8.2, 15.5))
    X = draw_board(ax, True)
    used = set()
    for p in PARTS:
        for num, (n, h) in p['pins'].items():
            used.add(h)
            ax.add_patch(Circle((X(h[0]), h[1]), 0.3, fc='#d8d8d8', ec='#555', lw=0.6, zorder=3))
    for net, pts in BARE:
        poly(ax, pts, X, '#9a9a9a', 4.2, 4)
        poly(ax, pts, X, ncol(net), 1.4, 5)
    for i, w in enumerate(WIRES, 1):
        pts = [(n[0] / 2, n[1] / 2) for n in simplify(w['path'])]
        o = {'In1.Cu': 0.0, 'In2.Cu': 0.17, 'In3.Cu': -0.17, 'In4.Cu': 0.3}[w['layer']]
        if o and len(pts) > 2:
            pts = [pts[0]] + [(p[0] + o, p[1] + o) for p in pts[1:-1]] + [pts[-1]]
        elif o:
            a_, b_ = pts
            pts = [a_, (a_[0] + o, a_[1] + o), (b_[0] + o, b_[1] + o), b_]
        poly(ax, pts, X, 'white', 3.6, 6)
        poly(ax, pts, X, ncol(w['net']), 2.2, 7)
        a, b = pts[0], pts[-1]
        for e in (a, b):
            ax.add_patch(Circle((X(e[0]), e[1]), 0.17, fc=ncol(w['net']), ec='black', lw=0.4, zorder=8))
        mid = pts[len(pts) // 2] if len(pts) > 2 else ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
        ax.text(X(mid[0]), mid[1], f'W{i}', fontsize=5.5, ha='center', va='center', zorder=9,
                bbox=dict(boxstyle='round,pad=0.12', fc='white', ec=ncol(w['net']), lw=0.6))
    for p in PARTS:
        for num, (n, h) in p['pins'].items():
            ax.text(X(h[0]) + 0.3, h[1] + 0.3, f"{p['ref']}.{num}", fontsize=3.6, color='#003366', zorder=10)
    ax.text(6, -2.0, 'USB-C end  (viewed from solder side, mirrored)', ha='center', fontsize=9, weight='bold')
    # bus captions
    ax.text(X(4) + 0.12, 21.5, 'GND bus', rotation=90, fontsize=6, color='black', zorder=11, weight='bold',
            bbox=dict(boxstyle='round,pad=0.1', fc='white', ec='none', alpha=0.8))
    ax.text(X(5) + 0.12, 15.0, '+5V bus', rotation=90, fontsize=6, color='#d62728', zorder=11, weight='bold',
            bbox=dict(boxstyle='round,pad=0.1', fc='white', ec='none', alpha=0.8))
    ax.text(X(12) + 0.12, 21.5, 'GND bus', rotation=90, fontsize=6, color='black', zorder=11, weight='bold',
            bbox=dict(boxstyle='round,pad=0.1', fc='white', ec='none', alpha=0.8))
    ax.set_title('Rev C (L293D) - bottom (solder) side', fontsize=11, weight='bold')
    ax.set_xlim(-1.8, COLS + 0.8); ax.set_ylim(-2.6, ROWS + 1.2)
    ax.set_aspect('equal'); ax.axis('off')
    fig.savefig(path, dpi=170, bbox_inches='tight'); plt.close(fig)

if __name__ == '__main__':
    top_view(sys.argv[1]); bottom_view(sys.argv[2])
    print('ok')
