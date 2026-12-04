"""
Point-to-point wire planner for the perfboard.

Bare wires (spec.BARE) and top jumpers (spec.TOP) are fixed. Every net that is still split
into islands gets insulated (Kynar) wires on the solder side, routed Manhattan on a half-pitch
grid so a wire never passes over a hole that holds another net's lead.  Wires are packed onto
'wire layers' (In1..In4 in KiCad) only so that DRC can prove no two wires share a path segment;
physically they are all just insulated wires on the bottom side.
"""
import heapq, itertools
from spec import PARTS, BARE, TOP, COLS, ROWS

HC, HR = 2 * (COLS - 1), 2 * (ROWS - 1)          # half-grid extents (inclusive)
LAYERS = ['In1.Cu', 'In2.Cu', 'In3.Cu', 'In4.Cu']

def H(c, r):  # hole -> half-grid node
    return (2 * c, 2 * r)

def expand(poly):
    """polyline through hole centres -> list of holes passed through (orthogonal segments only)"""
    out = []
    for (c1, r1), (c2, r2) in zip(poly, poly[1:]):
        assert c1 == c2 or r1 == r2, ('non-orthogonal bare wire', poly)
        n = max(abs(c2 - c1), abs(r2 - r1))
        for k in range(n + 1):
            p = (c1 + (c2 - c1) * k // n, r1 + (r2 - r1) * k // n)
            if not out or out[-1] != p:
                out.append(p)
    return out

def build():
    pad_net = {}      # hole -> net  (pads only)
    pad_ref = {}      # hole -> 'U1.3'
    for p in PARTS:
        for num, (net, hole) in p['pins'].items():
            assert hole not in pad_ref, ('two pads in one hole', hole, pad_ref.get(hole), p['ref'])
            pad_ref[hole] = f"{p['ref']}.{num}"
            pad_net[hole] = net
    # bare wires: check they never touch another net's pad, collect solder points per net
    hole_net = dict((h, n) for h, n in pad_net.items() if n)
    bare_holes = {}
    for net, poly in BARE + TOP:
        hs = expand(poly) if (net, poly) in BARE else [poly[0], poly[-1]]
        for h in hs:
            if h in pad_net and pad_net[h] != net:
                raise SystemExit(f'SHORT: bare {net} wire passes pad {pad_ref[h]} ({pad_net[h]}) at {h}')
            if h in bare_holes and bare_holes[h] != net:
                raise SystemExit(f'SHORT: bare {net} wire crosses bare {bare_holes[h]} at {h}')
            bare_holes[h] = net
            hole_net[h] = net
    return pad_net, pad_ref, bare_holes, hole_net

def islands(hole_net, pad_net):
    """union-find of holes per net using bare/top wires"""
    parent = {}
    def f(x):
        parent.setdefault(x, x)
        while parent[x] != x:
            parent[x] = parent[parent[x]]; x = parent[x]
        return x
    def u(a, b): parent[f(a)] = f(b)
    for net, poly in BARE + TOP:
        hs = expand(poly) if (net, poly) in BARE else [poly[0], poly[-1]]
        for a, b in zip(hs, hs[1:]):
            u(a, b)
    groups = {}
    for h, n in hole_net.items():
        if n is None: continue
        groups.setdefault(n, {}).setdefault(f(h), set()).add(h)
    return {n: list(g.values()) for n, g in groups.items()}

def route_all():
    pad_net, pad_ref, bare_holes, hole_net = build()
    occ = {L: {} for L in LAYERS}             # layer -> node -> net
    blocked = {H(*h): n for h, n in pad_net.items()}   # pads block other nets on every layer
    bare_nodes = {}
    for net, poly in BARE:
        hs = expand(poly)
        for a, b in zip(hs, hs[1:]):
            na, nb = H(*a), H(*b)
            mid = ((na[0] + nb[0]) // 2, (na[1] + nb[1]) // 2)
            for n in (na, mid, nb):
                bare_nodes[n] = net
    attach = {h: 1 for h in pad_net}            # hole -> things already soldered in it (lead = 1)
    wires = []
    isl = islands(hole_net, pad_net)

    def neighbours(n):
        x, y = n
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            if 0 <= nx <= HC and 0 <= ny <= HR:
                yield (nx, ny), (dx, dy)

    def dijkstra(net, layer, srcs, dsts):
        dst = set(dsts)
        pq, best = [], {}
        cnt = itertools.count()
        def busy(n):   # a solder joint here would touch another net's wire
            return any(occ[L2].get(n, net) != net for L2 in LAYERS)
        srcs = [s for s in srcs if not busy(s)]
        dst = {d for d in dst if not busy(d)}
        for s in srcs:
            c0 = 3.0 * attach.get((s[0] // 2, s[1] // 2), 0)
            best[(s, None)] = c0
            heapq.heappush(pq, (c0, next(cnt), s, None, None))
        prev = {}
        while pq:
            d, _, n, dirn, par = heapq.heappop(pq)
            if best.get((n, dirn), 1e9) < d: continue
            if n in dst and par is not None:
                path = [n]; key = (n, dirn)
                while key in prev:
                    key = prev[key]; path.append(key[0])
                return d, path[::-1]
            for m, dd in neighbours(n):
                if blocked.get(m, net) != net: continue
                if occ[layer].get(m, net) != net: continue
                c = 1.0
                if dirn is not None and dd != dirn: c += 2.5          # bend penalty
                if bare_nodes.get(m, net) != net: c += 0.6           # lying over another net's bare bus
                if m in dst:
                    c += 3.0 * attach.get((m[0] // 2, m[1] // 2), 0)   # spread landings
                nd = d + c
                if nd < best.get((m, dd), 1e9):
                    best[(m, dd)] = nd
                    prev[(m, dd)] = (n, dirn)
                    heapq.heappush(pq, (nd, next(cnt), m, dd, n))
        return None

    # route nets with most islands / longest spans first
    order = sorted(isl.items(), key=lambda kv: -len(kv[1]))
    for net, groups in order:
        if len(groups) < 2: continue
        connected = [groups[0]]
        rest = groups[1:]
        while rest:
            bestr = None
            for gi, g in enumerate(rest):
                src = [H(*h) for grp in connected for h in grp]
                dst = [H(*h) for h in g]
                for L in LAYERS:
                    r = dijkstra(net, L, src, dst)
                    if r and (bestr is None or r[0] + LAYERS.index(L) * 4.0 < bestr[0]):
                        bestr = (r[0] + LAYERS.index(L) * 4.0, r[1], L, gi)
            if bestr is None:
                raise SystemExit(f'cannot route {net}')
            _, path, L, gi = bestr
            for n in path:
                occ[L][n] = net
            a, b = path[0], path[-1]
            for e in (a, b):              # joints are on every layer
                blocked[e] = net
            ha, hb = (a[0] // 2, a[1] // 2), (b[0] // 2, b[1] // 2)
            attach[ha] = attach.get(ha, 0) + 1
            attach[hb] = attach.get(hb, 0) + 1
            wires.append(dict(net=net, layer=L, path=path, a=ha, b=hb))
            connected.append(rest.pop(gi))
    return dict(pad_net=pad_net, pad_ref=pad_ref, bare_holes=bare_holes, wires=wires)

def simplify(path):
    """collapse collinear half-grid points -> corner list"""
    out = [path[0]]
    for i in range(1, len(path) - 1):
        a, b, c = out[-1], path[i], path[i + 1]
        if (b[0] - a[0]) * (c[1] - b[1]) != (b[1] - a[1]) * (c[0] - b[0]):
            out.append(b)
    out.append(path[-1])
    return out

if __name__ == '__main__':
    res = route_all()
    P = 2.54
    tot = 0
    for w in res['wires']:
        L = (len(w['path']) - 1) * P / 2
        tot += L
        print(f"{w['net']:14s} {w['layer']}  {res['pad_ref'].get(w['a'], 'bus')}{w['a']} -> "
              f"{res['pad_ref'].get(w['b'], 'bus')}{w['b']}  {L:5.1f} mm  bends={len(simplify(w['path']))-2}")
    print('wires', len(res['wires']), 'total', round(tot), 'mm')
