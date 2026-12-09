#!/bin/bash
# Builds "LED Matrix.app" in the project folder: a drag-and-drop uploader for the Mac.
# Drop photos (or a folder of them) on its icon, or double-click it: either way a window opens in the
# browser where each photo can be cropped before it is sent, and stored photos and settings are shown.
# The app calls tools/ledmatrix.py with the project's Python, so rebuild it if the project folder moves.
set -e
PRJ="$(cd "$(dirname "$0")/.." && pwd)"
APP="$PRJ/LED Matrix.app"
SRC="$(mktemp -d)/app.applescript"
cat > "$SRC" <<APPLESCRIPT
property py : "$PRJ/tools/.venv/bin/python"
property tool : "$PRJ/tools/ledmatrix_app.py"

-- Starts the crop-and-upload window (tools/ledmatrix_app.py) in the browser, handing it any dropped photos.
-- If the window is already open, the photos are added to it.
on launch(theItems)
	set args to ""
	repeat with f in theItems
		set args to args & " " & quoted form of POSIX path of f
	end repeat
	do shell script quoted form of py & " " & quoted form of tool & args & " > /dev/null 2>&1 &"
end launch

on open theItems
	launch(theItems)
end open

on run
	launch({})
end run
APPLESCRIPT
rm -rf "$APP"
osacompile -o "$APP" "$SRC"
echo "built: $APP"
