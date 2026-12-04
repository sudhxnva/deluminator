"""Netlist parity: spec  vs  schematic export  vs  PCB pads.  Run with /usr/bin/python3."""
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
from sexp import parse, unq
from spec import PARTS, OFFBOARD
import pcbnew

def norm(groups):
    # set of frozensets of 'REF.PIN' (drop single-pin nets)
    return {frozenset(g) for g in groups if len(g) > 1}

spec = {}
for p in PARTS:
    for num, (n, h) in p['pins'].items():
        if n: spec.setdefault(n, set()).add(f"{p['ref']}.{num}")
off = {r for r, *_ in OFFBOARD}

net = parse(open(sys.argv[1]).read())
sch = {}
for e in net:
    if isinstance(e, list) and e[0] == 'nets':
        for n in e[1:]:
            name = unq(n[2][1])
            nodes = [f"{unq(k[1][1])}.{unq(k[2][1])}" for k in n[3:] if k[0] == 'node']
            nodes = [x for x in nodes if x.split('.')[0] not in off and not x.startswith('#')]
            sch[name] = set(nodes)
b = pcbnew.LoadBoard(sys.argv[2])
pcb = {}
for fp in b.GetFootprints():
    for pad in fp.Pads():
        nn = pad.GetNetname()
        if nn: pcb.setdefault(nn, set()).add(f"{fp.GetReference()}.{pad.GetNumber()}")
A, B, C = norm(spec.values()), norm(sch.values()), norm(pcb.values())
print('nets  spec', len(A), ' sch', len(B), ' pcb', len(C))
print('spec==sch', A == B, '  spec==pcb', A == C)
for x in A ^ B: print('  sch diff', sorted(x))
for x in A ^ C: print('  pcb diff', sorted(x))
# off-board connections in schematic
for name, nodes in sch.items(): pass
