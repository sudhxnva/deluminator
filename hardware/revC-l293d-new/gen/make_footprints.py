"""Custom footprints for the Deluminator perfboard (KiCad 7 format)."""
import os, uuid
OUT = os.path.join(os.path.dirname(__file__), '..', 'Deluminator.pretty')

def tid(): return str(uuid.uuid4())

def line(x1,y1,x2,y2,layer,w):
    return f'  (fp_line (start {x1:.3f} {y1:.3f}) (end {x2:.3f} {y2:.3f}) (stroke (width {w}) (type solid)) (layer "{layer}") (tstamp {tid()}))\n'
def rect(x1,y1,x2,y2,layer,w):
    return line(x1,y1,x2,y1,layer,w)+line(x2,y1,x2,y2,layer,w)+line(x2,y2,x1,y2,layer,w)+line(x1,y2,x1,y1,layer,w)
def text(kind,val,x,y,layer,size=1.0):
    return (f'  (fp_text {kind} "{val}" (at {x:.3f} {y:.3f}) (layer "{layer}")\n'
            f'    (effects (font (size {size} {size}) (thickness {size*0.15:.3f})))\n    (tstamp {tid()})\n  )\n')
def pad(num,x,y,shape='circle',size=1.8,drill=1.0):
    return (f'  (pad "{num}" thru_hole {shape} (at {x:.3f} {y:.3f}) (size {size} {size}) (drill {drill}) '
            f'(layers "*.Cu" "*.Mask") (tstamp {tid()}))\n')

def write(name, descr, body):
    s = (f'(footprint "{name}" (version 20221018) (generator pcbnew)\n  (layer "F.Cu")\n'
         f'  (descr "{descr}")\n  (attr through_hole)\n') + body + ')\n'
    open(os.path.join(OUT, name + '.kicad_mod'), 'w').write(s)

P = 2.54
# ---------------- XIAO ESP32-S3 on 2.54 mm male headers ----------------
# Pin 1 (D0) at origin, pins 1-7 run +y, pins 8-14 run back up at x = 15.24 (DIP-like).
# Top view, USB-C at -y.  Board outline 17.8 x 21.0 mm; pins assumed centred along the 21 mm length.
names = ['D0','D1','D2','D3','D4','D5','D6','D7','D8','D9','D10','3V3','GND','5V']
b = ''
b += text('reference','REF**',7.62,-6.0,'F.SilkS')
b += text('value','XIAO_ESP32S3_THT',7.62,20.0,'F.Fab')
x0, x1 = 7.62-8.9, 7.62+8.9
y0, y1 = 7.62-10.5, 7.62+10.5          # 21 mm long, centred on the pin field
b += rect(x0,y0,x1,y1,'F.Fab',0.1)
b += rect(x0-0.25,y0-0.25,x1+0.25,y1+0.25,'F.CrtYd',0.05)
b += rect(x0,y0,x1,y1,'F.SilkS',0.12)
# USB-C receptacle (8.94 x 7.35), front face assumed ~1.3 mm proud of the XIAO PCB edge
b += rect(7.62-4.47, y0-1.3, 7.62+4.47, y0-1.3+7.35, 'F.Fab', 0.1)
b += rect(7.62-4.47, y0-1.3, 7.62+4.47, y0-1.3+7.35, 'F.SilkS', 0.12)
b += text('user','USB-C',7.62,y0+1.5,'F.SilkS',0.8)
for i in range(7):
    b += pad(i+1, 0, i*P, 'rect' if i==0 else 'circle')
    b += text('user', names[i], 1.9, i*P, 'F.Fab', 0.6)
for i in range(7):
    n = 8+i
    b += pad(n, 15.24, (6-i)*P)
    b += text('user', names[n-1], 15.24-2.1, (6-i)*P, 'F.Fab', 0.6)
write('XIAO_ESP32S3_THT', 'Seeed XIAO ESP32-S3 on 2.54mm headers, 15.24mm row pitch. Outline 21x17.8mm; USB-C overhang approximate - verify', b)

print('ok')
