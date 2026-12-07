#!/bin/zsh
# Fertigungsdaten erzeugen: Gerber + Bohrdaten (ZIP), Bestueckungsdaten, Stueckliste, STEP, PDFs
set -e
cd "$(dirname "$0")/.."
KC=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
PCB=kicad/yarc-board.kicad_pcb
OUT=${OUT:-fertigung/rev2}   # Rev 1 liegt eingefroren in rev1/
rm -rf "${OUT:?}/gerber"; mkdir -p $OUT/gerber
$KC pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
    --use-drill-file-origin --subtract-soldermask -o $OUT/gerber/ $PCB >/dev/null
$KC pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 \
    -o $OUT/gerber/ $PCB >/dev/null
(cd $OUT/gerber && rm -f ../yarc-board_gerber.zip && zip -q ../yarc-board_gerber.zip *)
$KC pcb export pos --format csv --units mm --side both --exclude-dnp -o $OUT/yarc-board_bestueckung.csv $PCB >/dev/null
$KC sch export bom --fields 'Reference,Value,Footprint,MPN,Bezug,${QUANTITY}' --labels 'Referenz,Wert,Footprint,MPN,Bezug,Anzahl' \
    --group-by 'Value,Footprint,MPN' --exclude-dnp -o $OUT/yarc-board_BOM.csv kicad/yarc-board.kicad_sch >/dev/null
$KC pcb export step --subst-models --force -o $OUT/yarc-board.step $PCB >/dev/null 2>&1 || echo "STEP-Export mit Warnungen"
$KC pcb export pdf --layers F.Cu,F.SilkS,Edge.Cuts --mode-single -o $OUT/yarc-board_top.pdf $PCB >/dev/null
$KC pcb export pdf --layers B.Cu,B.SilkS,Edge.Cuts --mode-single --mirror -o $OUT/yarc-board_bottom.pdf $PCB >/dev/null
$KC pcb drc --severity-all -o $OUT/yarc-board_DRC.txt $PCB | grep Found
ls -la $OUT $OUT/gerber
