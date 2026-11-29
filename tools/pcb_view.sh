#!/bin/sh
# Render chosen board layers to a cropped PNG:  pcb_view.sh OUT [LAYERS] [DPI]
cd "$(dirname "$0")/.."
CLI=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
OUT=${1:-tools/_view}
LAYERS=${2:-F.Cu,F.SilkS,F.CrtYd,F.Fab,Edge.Cuts}
DPI=${3:-300}
"$CLI" pcb export pdf --mode-single -l "$LAYERS" -o "$OUT.pdf" led_matrix_driver.kicad_pcb >/dev/null 2>&1
# board is at page (100,60) mm, 90 x 60 mm; crop with a 3 mm margin
X=$(python3 -c "print(int(97/25.4*$DPI))"); Y=$(python3 -c "print(int(57/25.4*$DPI))")
W=$(python3 -c "print(int(96/25.4*$DPI))"); H=$(python3 -c "print(int(66/25.4*$DPI))")
pdftoppm -r $DPI -png -singlefile -x $X -y $Y -W $W -H $H "$OUT.pdf" "$OUT"
