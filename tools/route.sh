#!/bin/sh
# Full rebuild: schematic -> placed board -> prep -> (optional) autoroute.
set -e
cd "$(dirname "$0")/.."
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
tools/pcb.sh > tools/_pcb.log 2>&1 || { tail -5 tools/_pcb.log; echo 'board build failed'; exit 1; }
$PY tools/pcb_route.py prep 2>&1 | grep -v wxApp
# "route.sh auto" runs the autorouter again and replaces tools/routed.ses; without it the saved result is reused.
if [ "$1" = "auto" ]; then $PY tools/pcb_route.py auto ${2:-60} 2>&1 | grep -v "wxApp\|memory leak"; cp tools/_route.ses tools/routed.ses; fi
$PY tools/pcb_route.py import 2>&1 | grep -v "wxApp\|memory leak"
