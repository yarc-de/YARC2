#!/bin/zsh
# Platine neu erzeugen und DRC laufen lassen
cd "$(dirname "$0")/.."
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
KC=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
$KC sch export netlist --format kicadsexpr -o tools/yarc.net kicad/yarc-board.kicad_sch >/dev/null 2>&1
$PY tools/gen_pcb.py "$@" 2>&1 | grep -v "memory leak\|wxApp\|stdpbase" 
if [[ "$*" == *--route* ]]; then
  # knappe Freerouting-Ecken auf 0,15 mm Bahnbreite zuruecknehmen
  $KC pcb drc --format json -o /tmp/drc.json kicad/yarc-board.kicad_pcb >/dev/null 2>&1
  $PY tools/fix_clearance.py kicad/yarc-board.kicad_pcb /tmp/drc.json 2>&1 | grep -v "memory leak\|wxApp\|stdpbase"
fi
$KC pcb drc --severity-all -o /tmp/drc.rpt kicad/yarc-board.kicad_pcb 2>&1 | grep "Found"
grep "^\[" /tmp/drc.rpt | sed 's/;.*//' | sort | uniq -c
