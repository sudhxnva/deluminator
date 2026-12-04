import os
"""Tiny s-expression reader/writer good enough for KiCad symbol libraries."""
import re
TOK = re.compile(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()]+')

def parse(text):
    stack, cur = [], []
    for m in TOK.finditer(text):
        t = m.group(0)
        if t == '(':
            stack.append(cur); cur = []
        elif t == ')':
            done = cur; cur = stack.pop(); cur.append(done)
        else:
            cur.append(t)
    return cur[0]

def dump(x, ind=0):
    if not isinstance(x, list):
        return x
    if all(not isinstance(e, list) for e in x) and len(' '.join(x)) < 100:
        return '(' + ' '.join(x) + ')'
    inner = [dump(e, ind + 1) for e in x]
    out = '(' + inner[0]
    for e in inner[1:]:
        out += '\n' + '  ' * (ind + 1) + e if e.startswith('(') else ' ' + e
    return out + ')'

def unq(s): return s[1:-1] if s.startswith('"') else s

_cache = {}
def lib_symbol(lib_id, custom_path=None):
    lib, name = lib_id.split(':')
    path = custom_path if lib == 'Deluminator' else os.path.join(os.environ.get('KICAD_SYM', '/Applications/KiCad/KiCad.app/Contents/SharedSupport/symbols'), lib + '.kicad_sym')
    if path not in _cache:
        _cache[path] = parse(open(path).read())
    for e in _cache[path][1:]:
        if isinstance(e, list) and e[0] == 'symbol' and unq(e[1]) == name:
            return e
    raise KeyError(lib_id)

def pins_of(sym):
    """-> {number: (x, y, angle, length, name)} in symbol coordinates (y up)"""
    out = {}
    def walk(e):
        for c in e:
            if isinstance(c, list):
                if c[0] == 'pin':
                    at = next(k for k in c if isinstance(k, list) and k[0] == 'at')
                    ln = next(k for k in c if isinstance(k, list) and k[0] == 'length')
                    num = next(k for k in c if isinstance(k, list) and k[0] == 'number')
                    nm = next(k for k in c if isinstance(k, list) and k[0] == 'name')
                    out[unq(num[1])] = (float(at[1]), float(at[2]), float(at[3]) if len(at) > 3 else 0.0,
                                        float(ln[1]), unq(nm[1]))
                else:
                    walk(c)
    walk(sym)
    return out
