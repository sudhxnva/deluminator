#!/bin/sh
# Regenerate everything from gen/spec.py (needs KiCad 7+ python module for build_pcb.py)
set -e
KPY=${KPY:-/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3}
KCLI=${KCLI:-/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli}
TMP=${TMPDIR:-/tmp}
cd "$(dirname "$0")/gen"
python3 make_footprints.py
python3 make_symbols.py
"$KPY" build_pcb.py
python3 fix_pro.py ../Deluminator.kicad_pro
python3 gen_sch.py
cd ..
"$KCLI" sch export netlist --format kicadsexpr -o "$TMP"/sch.net Deluminator.kicad_sch >/dev/null
python3 gen/fix_pro.py Deluminator.kicad_pro && "$KCLI" pcb drc --severity-all -o out/drc_report.txt Deluminator.kicad_pcb >/dev/null || true
"$KPY" gen/check_nets.py "$TMP"/sch.net Deluminator.kicad_pcb
grep -E "Found" out/drc_report.txt
cd gen
python3 render.py ../out/top_side.png ../out/bottom_side.png
python3 render_extra.py
python3 bom.py >/dev/null
cd ..
sed "s/(on_board no)/(on_board yes)/g" Deluminator.kicad_sch > "$TMP"/erc_all.kicad_sch
"$KCLI" sch export netlist --format kicadsexpr -o "$TMP"/erc_all.net "$TMP"/erc_all.kicad_sch >/dev/null
python3 gen/erc_lite.py "$TMP"/erc_all.net Deluminator.kicad_sch out/erc_report.txt | tail -1
"$KCLI" sch export pdf -o out/schematic.pdf Deluminator.kicad_sch >/dev/null
"$KCLI" pcb export pdf -o out/pcb_top_1to1.pdf --layers "F.SilkS,F.Fab,Edge.Cuts,User.1,User.2" Deluminator.kicad_pcb >/dev/null
"$KCLI" pcb export pdf -o out/pcb_bottom_wiring_1to1_mirrored.pdf --mirror --layers "B.Cu,In1.Cu,In2.Cu,In3.Cu,In4.Cu,Edge.Cuts,User.1" Deluminator.kicad_pcb >/dev/null
cd gen && python3 render.py ../out/top_side.svg ../out/bottom_side.svg >/dev/null
