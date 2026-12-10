# LED matrix driver

An STM32F411 board that drives one Waveshare 64x64 P2 HUB75 LED panel and
shows photos, GIFs and short videos uploaded over USB as a slideshow. The board is a 2-layer,
90 x 60 mm design made and assembled by JLCPCB, with a 3D-printed stand
that holds the panel at 60 degrees.

![Board render](docs/img/render_iso.png)

## Photos

The finished build: the panel on its printed stand, running four of the
built-in animations.

<p>
  <img src="docs/img/photos/panel_tree.jpg" width="24%" alt="The panel showing the Christmas tree animation">
  <img src="docs/img/photos/panel_snow.jpg" width="24%" alt="The panel showing the snow scene with a cabin and a snowman">
  <img src="docs/img/photos/panel_frost.jpg" width="24%" alt="The panel showing the frosty window animation">
  <img src="docs/img/photos/panel_globe.jpg" width="24%" alt="The panel, seen from the side, showing the snow globe animation">
</p>

Left to right: `tree`, `snow`, `frost` and `globe`. The animations are
described in [firmware/README.md](firmware/README.md).

A phone clip of the slideshow moving through `peppermint`, `sleigh` and
`hearth`:

<img src="docs/img/photos/clip.webp" width="400" alt="The panel playing the peppermint, sleigh and hearth animations">

The same clip is in the repository as an MP4 without sound, to download:
[docs/img/photos/clip.mp4](docs/img/photos/clip.mp4).

The driver board is mounted on the back of the stand. The ribbon cable
and the four-wire power lead go to the panel, and the barrel jack brings
in 5 V. The green LED shows power and the amber one is the status LED.
The board sits with its power connectors at the bottom, so its labels
read upside down in the close-up.

<p>
  <img src="docs/img/photos/stand_back.jpg" width="35%" alt="Back of the stand with the driver board, the ribbon cable and the power leads">
  <img src="docs/img/photos/board_closeup.jpg" width="62%" alt="Close-up of the driver board on the stand">
</p>

## What is here

| Folder | Contents |
|---|---|
| `*.kicad_*` | KiCad 10 project: schematic (5 sheets) and PCB |
| `docs/` | Requirements, pin map, BOM, placement, routing, fabrication and cabling notes, schematic PDF |
| `fab/` | Gerbers, BOM and placement files as sent to JLCPCB |
| `firmware/` | Bare-metal firmware with a plain Makefile; see [firmware/README.md](firmware/README.md) |
| `mech/` | Stand and assembly models; `stand.stl` is the file to print. See [mech/README.md](mech/README.md) |
| `tools/` | Scripts that generate the schematic, PCB, fab files, stand and block diagrams, and `ledmatrix.py` for uploading photos |

## Block diagrams

**Hardware.** A 5 V supply feeds the panel directly, through a fuse and
a reverse-polarity MOSFET, and the microcontroller through a 3.3 V
regulator. The 14 panel signals leave the STM32 at 3.3 V and reach the
panel at 5 V through two buffers. USB carries data only.

![Hardware block diagram](docs/img/hardware_block.svg)

**Firmware.** Commands from the Mac arrive over a USB serial port.
Pictures are kept in the flash chip, and the player hands one 64 x 64
frame at a time to the display driver, which scans the panel from a
timer interrupt.

![Firmware block diagram](docs/img/firmware_block.svg)

Both are drawn by `tools/block_diagrams.py`. Part by part, the hardware
is in `docs/` (schematic PDF, pin map, BOM) and the firmware in
[firmware/README.md](firmware/README.md).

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
