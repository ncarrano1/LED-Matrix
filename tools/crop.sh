#!/bin/sh
# crop.sh OUT X Y W H [LAYERS] [DPI]   (board mm) -> OUT.png
cd "$(dirname "$0")/.."
CLI=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
OUT=$1; LAYERS=${6:-F.Cu,F.SilkS,Edge.Cuts}; DPI=${7:-1000}
"$CLI" pcb export pdf --mode-single -l "$LAYERS" -o "$OUT.pdf" led_matrix_driver.kicad_pcb >/dev/null 2>&1
X=$(python3 -c "print(int((100+$2)/25.4*$DPI))"); Y=$(python3 -c "print(int((60+$3)/25.4*$DPI))")
W=$(python3 -c "print(int($4/25.4*$DPI))"); H=$(python3 -c "print(int($5/25.4*$DPI))")
pdftoppm -r $DPI -png -singlefile -x $X -y $Y -W $W -H $H "$OUT.pdf" "$OUT"; rm -f "$OUT.pdf"
