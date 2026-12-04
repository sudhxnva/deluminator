"""Build Deluminator.kicad_pcb with KiCad 7 pcbnew API (run with /usr/bin/python3)."""
import os, sys, json
sys.path.insert(0, os.path.dirname(__file__))
import pcbnew
from spec import PARTS, BARE, TOP, COLS, ROWS, P, xy
from router import route_all, simplify, expand

PROJ = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
SYSFP = os.environ.get('KICAD_FP', '/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints')
MM = pcbnew.FromMM

def fp_lib_path(lib):
    if lib == 'Deluminator':
        return os.path.join(PROJ, 'Deluminator.pretty')
    return os.path.join(SYSFP, lib + '.pretty')

def V(x, y): return pcbnew.VECTOR2I(MM(x), MM(y))

def hole_of(pos):
    x, y = pcbnew.ToMM(pos.x), pcbnew.ToMM(pos.y)
    c = (x - 100.0) / P; r = (ROWS - 1) - (y - 100.0) / P
    return (round(c, 3), round(r, 3))

res = route_all()
board = pcbnew.BOARD()
board.SetCopperLayerCount(6)
ds = board.GetDesignSettings()
ds.m_TrackMinWidth = MM(0.15)
ds.m_MinClearance = MM(0.2)
ds.m_CopperEdgeClearance = MM(0.3)
nc = ds.m_NetSettings.GetDefaultNetclass()
nc.SetClearance(MM(0.2)); nc.SetTrackWidth(MM(0.2))

nets = {}
def net(name):
    if name not in nets:
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni); nets[name] = ni
    return nets[name]

problems = []
for p in PARTS:
    lib, name = p['fp'].split(':')
    fp = pcbnew.FootprintLoad(fp_lib_path(lib), name)
    assert fp, p['fp']
    fp.SetReference(p['ref']); fp.SetValue(p['value'])
    fp.SetFPIDAsString(p['fp']) if hasattr(fp, 'SetFPIDAsString') else None
    fp.SetOrientationDegrees(p['rot'])
    ax, ay = xy(*p['pins']['1'][1])
    fp.SetPosition(V(ax, ay))
    if p['ref'] == 'J10':
        fp.Models().clear()      # J10 = two wire holes under the XIAO (wires enter from the solder side); a header would hit the module
    board.Add(fp)
    for pad in fp.Pads():
        # the copper is the perfboard's own (about 1.8 mm pads, 1.0 mm holes), not the library footprint's
        if pad.GetSize().x > MM(1.8) or pad.GetSize().y > MM(1.8):
            pad.SetSize(pcbnew.VECTOR2I(MM(1.8), MM(1.8)))
        if pad.GetDrillSize().x > MM(1.0):
            pad.SetDrillSize(pcbnew.VECTOR2I(MM(1.0), MM(1.0)))
        num = pad.GetNumber()
        if num not in p['pins']:
            problems.append(f"{p['ref']} pad {num} not in spec"); continue
        nname, hole = p['pins'][num]
        got = hole_of(pad.GetPosition())
        if abs(got[0] - hole[0]) > 0.03 or abs(got[1] - hole[1]) > 0.03:
            problems.append(f"{p['ref']}.{num} expected {hole} got {got}")
        if nname:
            pad.SetNet(net(nname))
    fp.Reference().SetVisible(True)
if problems:
    print('\n'.join(problems)); sys.exit(1)

def add_track(netname, layer, pts, width):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(V(x1, y1)); t.SetEnd(V(x2, y2))
        t.SetWidth(MM(width)); t.SetLayer(layer); t.SetNet(net(netname))
        board.Add(t)

BCU, FCU = pcbnew.B_Cu, pcbnew.F_Cu
inner = {'In1.Cu': pcbnew.In1_Cu, 'In2.Cu': pcbnew.In2_Cu, 'In3.Cu': pcbnew.In3_Cu, 'In4.Cu': pcbnew.In4_Cu}
for netname, poly in BARE:
    add_track(netname, BCU, [xy(*h) for h in poly], 0.6)
for netname, poly in TOP:
    add_track(netname, FCU, [xy(*h) for h in poly], 0.5)
def hxy(n):  # half-grid node -> mm
    return xy(n[0] / 2, n[1] / 2)
for w in res['wires']:
    add_track(w['net'], inner[w['layer']], [hxy(n) for n in simplify(w['path'])], 0.2)

# a soldered joint where a wire lands on a bus hole that has no component pad -> model as a via
pad_holes = set(res['pad_net'].keys())
via_pts = set()
for w in res['wires']:
    for h in (w['a'], w['b']):
        if h not in pad_holes: via_pts.add((h, w['net']))
for netname, poly in TOP:
    for h in (poly[0], poly[-1]):
        if h not in pad_holes: via_pts.add((tuple(h), netname))
for h, netname in sorted(via_pts):
    v = pcbnew.PCB_VIA(board); v.SetPosition(V(*xy(*h))); v.SetWidth(MM(1.6)); v.SetDrill(MM(0.9))
    v.SetViaType(pcbnew.VIATYPE_THROUGH); v.SetNet(net(netname)); board.Add(v)
print('joint vias', sorted(via_pts))

# board outline: half a pitch beyond the outer holes
x0, y0 = xy(-0.5, ROWS - 0.5)
x1, y1 = xy(COLS - 0.5, -0.5)
for a, b in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(V(*a)); s.SetEnd(V(*b)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(MM(0.1))
    board.Add(s)
# perfboard hole grid on User.1 (visual only) + row/column labels on User.2
for c in range(COLS):
    for r in range(ROWS):
        s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_CIRCLE)
        cx, cy = xy(c, r); s.SetCenter(V(cx, cy)); s.SetEnd(V(cx + 0.5, cy))
        s.SetLayer(pcbnew.User_1); s.SetWidth(MM(0.05)); board.Add(s)
def label(txt, x, y, layer, size=0.8):
    t = pcbnew.PCB_TEXT(board); t.SetText(txt); t.SetPosition(V(x, y)); t.SetLayer(layer)
    t.SetTextSize(V(size, size)); t.SetTextThickness(MM(size * 0.15)); board.Add(t)
for c in range(COLS):
    label(str(c), *xy(c, -1.3), pcbnew.User_2, 0.7)
for r in range(ROWS):
    label(str(r), *xy(-1.4, r), pcbnew.User_2, 0.7)
# connector labels on silkscreen (outside the pads, toward board end)
for p in PARTS:
    if p['ref'].startswith('J') and p['ref'] not in ('JP1', 'J10', 'J9'):
        c, r = p['pins']['1'][1]
        label(p['value'], *xy(c, r - 0.75), pcbnew.F_SilkS, 0.6)
label('AMP', *xy(7, 25.25), pcbnew.F_SilkS, 0.6)
label('JP1', *xy(1.0, 7.0), pcbnew.F_SilkS, 0.6)
label('USB-C', *xy(6, -0.9), pcbnew.F_SilkS, 0.9)

out = os.path.join(PROJ, 'Deluminator.kicad_pcb')
board.Save(out)
json.dump({'wires': res['wires']}, open(os.path.join(PROJ, 'gen', 'wires.json'), 'w'))
print('saved', out, 'footprints', len(PARTS), 'nets', len(nets))
