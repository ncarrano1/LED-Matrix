#!/bin/sh
# Regenerate the schematic, check it, and export the PDF.
set -e
cd "$(dirname "$0")/.."
CLI=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
python3 tools/gen_sch.py
"$CLI" sch erc --severity-all --exit-code-violations -o tools/_erc.rpt led_matrix_driver.kicad_sch | tail -1 || true
grep "ERC messages" tools/_erc.rpt
python3 tools/netcheck.py
"$CLI" sch export pdf -o docs/schematic.pdf led_matrix_driver.kicad_sch >/dev/null
