"""
Scripted electrical-rules check on the KiCad netlist (substitute for eeschema ERC, which the
KiCad 7 CLI available here does not provide).  Uses the pin electrical types KiCad exports.

Checks
  E1  net with a single pin (dangling)                         -> error
  E2  power_in pin on a net with no power_out / PWR_FLAG       -> error
  E3  two or more power_out pins on one net                    -> error
  E4  two or more output pins on one net                       -> error
  E5  input pin on a net with no output / bidirectional / passive driver -> error
  E6  symbol pin missing from every net and not no-connect     -> error
  W1  no_connect-flagged pin that is actually connected        -> warning
Usage: python3 erc_lite.py netlist.net schematic.kicad_sch report.txt
"""
import sys, re
from sexp import parse, unq

net = parse(open(sys.argv[1]).read())
sch = open(sys.argv[2]).read()
out = []

comps, nets = {}, {}
for e in net:
    if isinstance(e, list) and e[0] == 'components':
        for c in e[1:]:
            ref = unq(c[1][1]); comps[ref] = c
    if isinstance(e, list) and e[0] == 'nets':
        for n in e[1:]:
            name = unq(n[2][1])
            nodes = []
            for k in n[3:]:
                if k[0] != 'node': continue
                d = {x[0]: unq(x[1]) for x in k[1:] if isinstance(x, list)}
                nodes.append((d['ref'], d['pin'], d.get('pintype', '?'), d.get('pinfunction', '')))
            nets[name] = nodes

# no-connect flags: KiCad puts single-pin unconnected nets named unconnected-(...)
# PWR_FLAG: KiCad omits it from netlists; find the power symbol placed on the same point
syms = re.findall(r'\(symbol\s+\(lib_id "([^"]+)"\)\s+\(at ([-\d.]+) ([-\d.]+) [-\d.]+\).*?\(property "Value" "([^"]*)"', sch, re.S)
flags = {(x, y) for lib, x, y, v in syms if lib == 'power:PWR_FLAG'}
flagged = {v for lib, x, y, v in syms if lib.startswith('power:') and lib != 'power:PWR_FLAG' and (x, y) in flags}
errors, warnings = [], []
for name, nodes in nets.items():
    types = [t.split('+')[0] for _, _, t, _ in nodes]
    real = [n for n in nodes if not n[0].startswith('#')]
    nc = name.startswith('unconnected-')
    if len(nodes) == 1:
        if nc or 'no_connect' in nodes[0][2]:
            continue
        errors.append(f'E1 single-pin net {name}: {nodes}')
        continue
    if nc:
        warnings.append(f'W1 no-connect pin is connected: {name} {nodes}')
    pout = [n for n in nodes if n[2].startswith('power_out')]
    pin_ = [n for n in nodes if n[2].startswith('power_in')]
    outs = [n for n in nodes if n[2] == 'output']
    ins = [n for n in nodes if n[2] == 'input']
    drv = [n for n in nodes if n[2] in ('output', 'bidirectional', 'passive', 'tri_state', 'power_out')]
    if pin_ and not pout and name not in flagged:
        errors.append(f'E2 power input not driven on {name}: {[f"{r}.{p}" for r, p, *_ in pin_]}')
    if len(pout) > 1:
        errors.append(f'E3 power outputs collide on {name}: {[f"{r}.{p}" for r, p, *_ in pout]}')
    if len(outs) > 1:
        errors.append(f'E4 outputs collide on {name}: {[f"{r}.{p}" for r, p, *_ in outs]}')
    if ins and not drv:
        errors.append(f'E5 input not driven on {name}: {[f"{r}.{p}" for r, p, *_ in ins]}')

# every symbol pin accounted for
seen = {(r, p) for nodes in nets.values() for r, p, *_ in nodes}
lib_pins = {}
for e in net:
    if isinstance(e, list) and e[0] == 'libparts':
        for lp in e[1:]:
            lib = unq(lp[1][1]); part = unq(lp[2][1])
            for x in lp[3:]:
                if isinstance(x, list) and x[0] == 'pins':
                    lib_pins[(lib, part)] = [unq(pp[1][1]) for pp in x[1:]]
for ref, c in comps.items():
    if ref.startswith('#'): continue
    ls = [x for x in c if isinstance(x, list) and x[0] == 'libsource'][0]
    key = (unq(ls[1][1]), unq(ls[2][1]))
    for p in lib_pins.get(key, []):
        if (ref, p) not in seen:
            errors.append(f'E6 pin not in any net: {ref}.{p}')

n_nc = len(re.findall(r'\(no_connect', sch))
out.append('Deluminator rev B - scripted ERC on the exported KiCad netlist')
out.append(f'PWR_FLAG on: {sorted(flagged)}; off-board symbols included for the check')
out.append(f'components {len([c for c in comps if not c.startswith("#")])}, nets {len(nets)}, no-connect flags {n_nc}')
out += [f'** {len(errors)} errors, {len(warnings)} warnings **']
out += errors + warnings
open(sys.argv[3], 'w').write('\n'.join(out) + '\n')
print('\n'.join(out))
