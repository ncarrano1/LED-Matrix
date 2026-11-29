#!/bin/sh
# Rebuild the placed (unrouted) PCB from the schematic and placement table.
set -e
cd "$(dirname "$0")/.."
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
CLI=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
tools/build.sh
$PY tools/pcb_build.py > tools/_build.log 2>&1 || { grep -v wxApp tools/_build.log | tail -5; exit 1; }
grep -v wxApp tools/_build.log
python3 tools/set_rules.py
"$CLI" pcb drc --schematic-parity --severity-all -o tools/_drc.rpt led_matrix_driver.kicad_pcb >/dev/null
grep "^\*\* Found" tools/_drc.rpt
grep "^\[" tools/_drc.rpt | sed 's/(PCB.*//' | sort | uniq -c | sort -rn
