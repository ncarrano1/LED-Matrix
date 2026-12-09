#!/bin/bash
# Builds "LED Matrix.app" in the project folder: a drag-and-drop uploader for the Mac.
# Drop photos (or a folder of them) on its icon; double-click it for the other actions.
# The app calls tools/ledmatrix.py with the project's Python, so rebuild it if the project folder moves.
set -e
PRJ="$(cd "$(dirname "$0")/.." && pwd)"
APP="$PRJ/LED Matrix.app"
SRC="$(mktemp -d)/app.applescript"
cat > "$SRC" <<APPLESCRIPT
property py : "$PRJ/tools/.venv/bin/python"
property tool : "$PRJ/tools/ledmatrix.py"

on runTool(args)
	try
		return do shell script quoted form of py & " " & quoted form of tool & " " & args & " 2>&1"
	on error msg
		display dialog msg with title "LED Matrix" buttons {"OK"} default button 1 with icon caution
		error number -128
	end try
end runTool

on upload(theItems)
	set args to "upload"
	repeat with f in theItems
		set args to args & " " & quoted form of POSIX path of f
	end repeat
	set out to runTool(args)
	display dialog (last paragraph of out) with title "LED Matrix" buttons {"OK"} default button 1 giving up after 4
end upload

on open theItems
	upload(theItems)
end open

on run
	set actions to {"Add photos…", "Add a folder of photos…", "What is on the board", "Set brightness…", "Set seconds per photo…", "Remove one photo…", "Remove all photos"}
	set picked to choose from list actions with title "LED Matrix" with prompt "Tip: drop photos straight onto this app's icon." & return & return & "Or pick an action:" OK button name "Go"
	if picked is false then return
	set a to item 1 of picked
	if a is item 1 of actions then
		upload(choose file with prompt "Photos to put on the LED matrix" of type {"public.image"} with multiple selections allowed)
	else if a is item 2 of actions then
		upload({choose folder with prompt "Folder of photos to put on the LED matrix"})
	else if a is item 3 of actions then
		display dialog runTool("info") & return & runTool("list") with title "LED Matrix" buttons {"OK"} default button 1
	else if a is item 4 of actions then
		set v to text returned of (display dialog "Brightness, 0 to 100:" default answer "50" with title "LED Matrix")
		runTool("brightness " & quoted form of v)
	else if a is item 5 of actions then
		set v to text returned of (display dialog "Seconds each photo stays up:" default answer "10" with title "LED Matrix")
		runTool("interval " & quoted form of v)
	else if a is item 6 of actions then
		set v to text returned of (display dialog runTool("list") & return & return & "Slot number to remove:" default answer "" with title "LED Matrix")
		runTool("delete " & quoted form of v)
	else if a is item 7 of actions then
		display dialog "Remove every photo from the board?" with title "LED Matrix" buttons {"Cancel", "Remove all"} default button 1 with icon caution
		runTool("clear")
	end if
end run
APPLESCRIPT
rm -rf "$APP"
osacompile -o "$APP" "$SRC"
echo "built: $APP"
