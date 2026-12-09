# LED matrix driver

An STM32F411 board that drives one Waveshare 64x64 P2 HUB75 LED panel and
shows photos, GIFs and short videos uploaded over USB as a slideshow. The board is a 2-layer,
90 x 60 mm design made and assembled by JLCPCB, with a 3D-printed stand
that holds the panel at 60 degrees.

![Board render](docs/img/render_iso.png)

## What is here

| Folder | Contents |
|---|---|
| `*.kicad_*` | KiCad 10 project: schematic (5 sheets) and PCB |
| `docs/` | Requirements, pin map, BOM, placement, routing, fabrication and cabling notes, schematic PDF |
| `fab/` | Gerbers, BOM and placement files as sent to JLCPCB |
| `firmware/` | Bare-metal firmware with a plain Makefile; see [firmware/README.md](firmware/README.md) |
| `mech/` | Stand and assembly models; `stand.stl` is the file to print. See [mech/README.md](mech/README.md) |
| `tools/` | Scripts that generate the schematic, PCB, fab files and stand, and `ledmatrix.py` for uploading photos |

## Using it

Power the board from a 5 V, 4 A, center-positive supply. USB carries data
only. With the firmware loaded:

    tools/.venv/bin/python tools/ledmatrix.py upload photo1.jpg photo2.png

On a Mac, `tools/make_app.sh` builds an app with a crop window: drop
photos on its icon, choose the part of each to keep, and send it.

`ledmatrix.py` needs Python with `pyserial` and `Pillow`. Run it with no
arguments for the other commands (brightness, time per photo, delete and
so on). The USER button steps to the next photo.

## Status

Board revision 0.1 is built and working: power, MCU, USB, flash and the
panel interface have all been exercised by the firmware. Known open
points are listed in `docs/fabrication.md` and `firmware/README.md`.
