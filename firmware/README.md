# Firmware

Bare-metal firmware for the led_matrix_driver board: no vendor libraries,
built with a plain Makefile.

It shows photos stored in the board's flash chip on the 64x64 panel, as a
slideshow with a short fade between photos. GIFs and short videos play
as clips in the same slideshow. Everything is uploaded over USB with
`tools/ledmatrix.py` or the Mac app.

![Firmware block diagram](../docs/img/firmware_block.svg)

| File | What it does |
|---|---|
| `main.c` | Clock set-up, photo store, slideshow, commands from the computer |
| `display.c` | HUB75 scan, 10 bits per colour, gamma correction |
| `usb.c` | USB serial port (CDC-ACM) on the STM32's own USB core |
| `flash.c` | W25Q128 SPI flash driver |
| `effects.c` | Built-in animations: fire, particles, Game of Life |
| `effects_xmas.c` | Eight Christmas animations |
| `effects_carol.c` | The 3D city, and the two rides through it: Scrooge's flight and Santa's sleigh ride |
| `effects_train.c` | The toy train: a lap round the Christmas tree from the locomotive |
| `effects_winter.c` | Five more Christmas scenes: snow globe, frosty window, sweater, bauble, northern lights |
| `effects_ski.c` | A ski run seen through the skier's goggles |
| `effects_antics.c` | Four bits of slapstick: two cats and a Christmas tree, the football, peppermint weightlifting, a can-can line |
| `effects_scenes.c` | Three quieter scenes: the elves' workshop, the Nativity, a sax player in the studio |
| `effects_draw.h` | Drawing and arithmetic helpers shared by the files above |
| `effects_figures.h` | Jointed figures for the last two files: limbs that reach for a point, an elf, a reindeer, a Santa hat |
| `effects_fur.h` | Cat fur and cats' eyes, shared by the train's cat and the two in the tree |
| `hw.h`, `startup.c`, `stm32f411ce.ld` | Register addresses, reset code, memory map |
| `test_pattern/` | The first, stand-alone test pattern firmware |

## Tools

Installed with Homebrew: `arm-none-eabi-gcc`, `arm-none-eabi-binutils`,
`stlink`, `open-ocd`, `dfu-util`, and `ffmpeg` for converting videos. The
upload tool needs `pyserial`, `Pillow` and `numpy`, which are installed
in `tools/.venv`.

## Build and flash

    make            # builds build/ledmatrix.bin
    make update     # over the board's own USB port; no buttons, no Nucleo
    make dfu        # the same, after putting the board in loader mode by hand
    make flash      # through the Nucleo's ST-LINK on P1

`make update` asks the running firmware to restart into the STM32's
built-in USB loader, then programs it with dfu-util. Photos and settings
are kept. If the firmware is not running, put the board in loader mode by
hand (hold BOOT, press RESET once, release BOOT) and use `make dfu`.

For `make flash`, quit STM32CubeProgrammer first: it holds the ST-LINK.
The cable from the Nucleo goes to P1 by pin number, not by the labels on
the Adafruit breakout: SWCLK to pin 2, SWDIO to pin 4, NRST to pin 1,
ground to pin 5, 3.3 V to pin 8. Do not leave the Nucleo connected to P1
while its USB is unplugged: it holds the MCU in reset.

## Using it

The board shows up on the Mac as a serial port once the 5 V supply is on
and the USB-C cable is plugged in. USB does not power the board. A
USB-A to USB-C cable works; a USB-C to USB-C cable did not get 5 V from
the Mac when tried (cause not yet found).

    tools/.venv/bin/python tools/ledmatrix.py upload photo1.jpg photo2.png
    tools/.venv/bin/python tools/ledmatrix.py info
    tools/.venv/bin/python tools/ledmatrix.py interval 30
    tools/.venv/bin/python tools/ledmatrix.py brightness 40
    tools/.venv/bin/python tools/ledmatrix.py flip none|x|y|xy

Or use the Mac app: run `tools/make_app.sh` once to build
`LED Matrix.app` in the project folder. Drop photos or a folder onto its
icon, or double-click it. A window opens in the browser where you:

- drag and zoom each photo to choose the square to keep, with the exact
  64x64 result shown beside it,
- pick a conversion style and send it to the panel,
- see the photos stored on the board, show or remove them,
- set brightness and seconds per photo.

The window is served by `tools/ledmatrix_app.py` on this Mac only
(127.0.0.1, with a random token in the address). It stops by itself a few
minutes after the page is closed. Rebuild the app if the project folder
moves.

HEIC photos from an iPhone are converted with macOS's `sips`. Files that
are not pictures are skipped and named at the end.

Run the tool with no arguments for the full list. Photos are cropped to a
centred square and shrunk to 64x64 on the Mac.

- **USER button:** next photo.
- **STAT LED:** slow blink while running, fast blink while talking to the Mac.
- With no photos stored it shows a test pattern: colour bars, a grey ramp,
  red, green and blue ramps, and a red block in the top-left corner.

## How the display is driven

Each photo is turned into 10 bit planes of linear light (sRGB is undone
with the table in `gamma_table.h`). For every row pair the firmware goes
through nine slots; in each it clocks 64 pixels into the panel, latches
them, and lights the row. TIM2 starts each slot; TIM3 makes the OE pulse
on PB1, so the short pulses are exact.

- Slots 1 to 8 show bits 2 to 9, lit for 0.5, 1, 2 ... 64 us.
- Slot 0 shows the two lowest bits, also for 0.5 us, but spread over four
  frames: bit 1 in two of them, bit 0 in one. On average they count for a
  half and a quarter of bit 2. This gives 10-bit depth without pulses
  shorter than 0.5 us and without slowing the refresh.

One refresh takes about 6.9 ms (about 144 per second).

The 64 bytes of a row are clocked into the panel by hardware. TIM1
makes exactly 64 clock pulses on PA7 (one-pulse mode with the repetition
counter), 16 timer ticks each, which is 6 MHz. One tick into each pulse
its channel 2 asks DMA2 (stream 2) to copy the next byte to the six data
pins, and the clock rises at tick 10. The slot interrupt only starts the
burst. Doing this by hand in the interrupt, as the first versions did,
kept the processor busy 40 % of the time.

At start-up the firmware proves this works before using it: it runs one
burst slowly, with the panel dark, and checks that PA7 rises exactly 64
times with the right byte on the data pins each time. If the check
fails it carries on by hand. `ledmatrix.py diag` says which is in use.

Turning a finished picture into the bit planes handles each pixel
together with the one 32 rows below it, since the two share a byte in
every plane, and writes each byte once. That takes a few milliseconds.
(The first version set bits one pixel at a time and took about 19 ms,
which limited every animation.)

Brightness and colour balance scale the pixel values, not the pulse
widths, so the pulses always keep their full width. Firmware 1.0 dimmed
by shortening the pulses, which at 50 % left the darkest steps at
0.25 us and below.

`gamma_table.h` holds the standard sRGB-to-linear curve as 256 16-bit
values.

## Photo conversion on the Mac

`ledmatrix.py` crops to a centred square and shrinks to 64x64 in one of
four styles, chosen with `--style` before the command:

| Style | What it does |
|---|---|
| `natural` (default) | Shrinks in linear light, then sharpens slightly |
| `plain` | Straight shrink, as firmware 1.0 uploads were |
| `vivid` | `natural` with more contrast and colour |
| `soft` | `natural` without sharpening, slightly less colour |

Shrinking in linear light keeps small bright details (lights, stars,
highlights) at their true brightness; a plain shrink makes them dim.

`compare photo.jpg` stores one photo in all four styles so they can be
judged on the panel. `preview photo.jpg out.png` writes the same
comparison to a file without needing the board. `balance R G B` sets the
strength of each colour, for a panel whose white looks tinted.

## Storage

W25Q128, 16 MB.

| From | What |
|---|---|
| 0x000000 | Settings, one sector |
| 0x004000 | 250 slots of 16 KiB, one per photo or clip |
| 0x400000 | Clip frames, 12 KiB each, to the end of the chip: 1,024 frames |

A photo slot holds a 4-byte marker, then 12,288 bytes of RGB from offset
0x100. A clip's slot holds its first frame in the same place, so it has a
still picture like any photo, and a header saying where its frames are,
how many, and how long each is shown. The marker or header is written
last, so something cut off by a power loss is never shown.

Clip frames are stored uncompressed. 1,024 frames is about 68 seconds at
15 frames a second, shared by all clips. Deleting a clip frees its
frames; clips are never moved, so space can become fragmented.

## Clips (GIFs and videos)

The Mac does the conversion: `ledmatrix.py` and the app turn a GIF or a
video into 64x64 frames at an even rate, at most 20 seconds per file.
GIFs keep their own speed (limited to 5 to 25 frames a second); videos
are taken at 15 frames a second with `ffmpeg`. There is no sound.

The board plays a clip in the slideshow like a photo. It always runs
through to its end, loops until the time per photo has passed, and then
gives way at the end of a run-through. If it is the only thing stored it
loops forever.

Fetching a frame from flash and preparing it takes about 33 ms, so the
board tops out at roughly 30 frames a second. Uploading takes about 0.2 s
per frame, mostly erasing flash; the panel shows the frames as they
arrive.

## Built-in animations

Twenty-seven animations are drawn live by the board, pixel by pixel. Three
general ones are in `effects.c`. Each can be added to the slideshow like a photo, from the
app or with `ledmatrix.py animation NAME`. It runs for the
time per photo and then gives way; if it is the only thing stored it
runs forever. It starts afresh, with a new random seed, each time.

| Animation | What it does |
|---|---|
| Fire | Heat rises from a bed of embers whose hot spots come and go, so separate flames form, flicker and lean |
| Particles | 22 discs of different sizes bounce off the walls and each other (elastic, heavier ones push lighter ones), flashing white on impact and leaving short trails |
| Life | Conway's Game of Life on a 64x64 wrap-around grid. New cells are pale green and age through teal to blue; dead cells leave a fading violet glow. A board that stops changing is reseeded |

Eight more are Christmas scenes, in `effects_xmas.c`:

| Animation | What it shows |
|---|---|
| `tree` | A Christmas tree with fairy lights twinkling at their own pace, a pulsing star, and falling snow |
| `snow` | A log cabin with a lit window and chimney smoke, a snowman, pines and hills under a starry sky, in falling snow |
| `lights` | Five sagging strings of coloured bulbs that cycle through five patterns: shimmer, chase, odd and even, random twinkle, rolling wave |
| `peppermint` | A glossy peppermint sweet whose red, white and green stripes spiral and turn |
| `sleigh` | Santa's sleigh and three reindeer flying across a full moon over snowy rooftops, trailing sparks |
| `hearth` | A brick fireplace with a live fire that lights the bricks, a garland with lights along the mantel, and four stockings |
| `greeting` | "MERRY CHRISTMAS * HO HO HO" scrolling in snow-capped red and green letters |
| `snowflakes` | Six-armed snow crystals in three sizes drifting down at different depths, glinting as they fall, over fine distant snow |

`ledmatrix.py animation christmas` adds every Christmas animation: these
eight and all the ones described below. The app has a button for each
and one for all.

![Christmas animations](../docs/img/christmas.png)

### Scrooge's flight (`carol`, in `effects_carol.c`)

The Ghost of Christmas Past pulls Scrooge by the hand over the rooftops
and through the streets of an industrial-age English city, seen through
Scrooge's eyes. One circuit takes 53 seconds: a dive into a street
canyon past a church spire, a run along it between lit windows and gas
lamps, a banked turn at the corner, a climb over snowy roofs with the
moon, a far skyline and a smoking factory chimney, and back round.

![Scrooge's flight](../docs/img/carol.png)

The city is not stored anywhere. It is a rule: a street every 20 units,
a building in every block, and a few numbers hashed from the block's
position that decide its height, roof and kind (house, church, factory,
open square). A handful of landmarks are placed on purpose along the
route. The picture is made by walking outward from the eye in each of
the 64 columns and asking the rule how high the city is at each step,
the "voxel space" method of early 1990s flight games, with one addition:
a step up in height is drawn as a wall with windows, not as more roof.
Steps are short close by and lengthen with distance, where fog hides the
coarseness. About 50 steps reach 120 units.

A building's edge lies somewhere between one step and the next. Within
60 units it is found properly, by halving the gap a few times, before
the wall or roof edge is drawn. Without that, edges jump from step to
step as the eye moves, which reads as shimmer.

On top of the city: gas lamps and factory smoke (hidden behind buildings
using a per-pixel distance buffer), snow streaming outward from the
point being flown toward, the ghost with its jet of light, robe, belt,
holly sprig and trailing motes, and Scrooge's nightshirt sleeve and hand
reaching up from the corner to the ghost's.

The flight path is a closed smooth curve through 17 waypoints, flown at
a constant 7.5 units a second however far apart the waypoints are. The
view turns toward a point 7 units ahead, banks into turns and tips with
dives and climbs, each eased so nothing snaps.
`tools/effects_preview.sh` builds this on a computer; the path was
checked there to stay at least 5 units clear of every building.

It keeps real time if frames run slow, and the slideshow lets it finish
a circuit before moving on, whatever the time per photo is set to. The scrolling greeting is likewise given time to finish its message.

### Santa's ride (`santa`, also in `effects_carol.c`)

Seen through Santa's eyes, a 45-second story:

1. He stands behind the sleigh in a street of houses, holding the sack
   by its neck, with the team waiting beyond and the moon framed between
   the housetops.
2. He swings the sack back and heaves it. It tumbles through an arc and
   lands behind the seat; the sleigh rocks and snow puffs up.
3. He walks up, steps over the side and sits. The back board passes
   under the eye and the curved front board comes up into view.
4. His mittens bring up the reins and flick them once.
5. The reindeer break into a gallop. The street runs past, with spray
   from the hooves.
6. The team rears up first, then the sleigh follows: up between the
   houses, past a church tower, over the roofs, with the reindeer
   against the moon.
7. A weaving cruise over the city, one swoop down toward the roofs, and
   a last climb at a swelling moon before it fades and begins again.

![Santa's ride](../docs/img/santa.png)

The city is the same one as in Scrooge's flight; `render_world` draws it
for both. The sleigh, the nine reindeer (four pairs and a red-nosed
leader), the sack and parcels are a small model in which every part has
a place (across, up, and forward along the sleigh) and is drawn at the
size its distance from the eye gives it. The eye moves through that
model as Santa walks up and sits down, so the same code draws the sleigh
from behind and from the seat. Once he is seated, the front board hides
the bottom of the picture, and the city is not drawn there at all.

The moon is placed by each flight: here dead ahead, and growing as the
sleigh makes for it. The slideshow lets the ride run to its end before
moving on.

### The toy train (`train`, in `effects_train.c`)

A lap of a toy railway round the Christmas tree, seen from the front of
the locomotive 4.5 cm above the living-room floor. One lap takes 40
seconds and joins up with itself, so it never cuts:

1. Out of a cardboard-box tunnel onto the rug.
2. Between presents that tower like buildings, each in its own paper.
3. Under the tree: boughs overhead strung with fairy lights, and glass
   baubles hanging down over the track.
4. Past the fireplace, flames going, a stocking each side.
5. Round a black-and-white cat. She watches the train come, lifts a paw,
   pats the track just ahead of it, and whips her tail off the rails at
   the last moment.
6. Back into the tunnel.

![The toy train](../docs/img/train.png)

Lengths are in units of 10 cm; the room is 5.2 by 4 m. Each frame is
built in layers, with a byte per pixel recording how far away the thing
drawn there is, so that nearer things cover farther ones:

1. Every pixel below the horizon is a point on the floor: rug, boards or
   hearthstone, lit by the fire, the tree's lights and the locomotive's
   lamp, and in deep shadow inside the tunnel.
2. Every pixel above it is one of: the outside of the tree (a skirt of
   boughs with a ragged lower edge), the underside of its boughs seen
   from below, the roof of the tunnel, a wall of the room (wallpaper,
   skirting board, fireplace, window, door, picture), or the ceiling.
3. The track: a sleeper every 1.5 cm or so and two rails, as flat strips
   close by and single lines far off.
4. Upright things: 23 boxes turned any way (presents, the tunnel's sides,
   a sofa, an armchair), the trunk and its stand, and ten baubles.
5. The cat (below), with her leg and tail as jointed limbs in the room.
6. The front of the locomotive and puffs from its chimney.

**The cat.** A long-haired black cat with a white bib, muzzle, blaze and
feet. She is built from about twenty rounded masses of fur, each shaded
as a ball would be: lit from the upper left by the fire (and flickering
with it), edged on the right by the lights of the tree, and streaked
with darker and paler strands that widen as she comes near. Black fur
takes only a sheen; white fur takes the light fully. The masses are
drawn nearest first, each marking the pixels it fills, so nothing is
shaded twice.

Her eyes are almond-shaped and tilted, with an iris paler toward the
pupil, a shadow under the upper lid and a point of light. The pupils are
slits when she is calm and open wide as the train comes. She follows it
with her eyes and then her head, blinks slowly, flicks an ear, and
shuffles her haunches just before she pats the track.

The leg she pats with is one of the two forelegs she sits on, whichever
is nearer the track. It lifts from where it stands, swings out from the
shoulder, comes down on the rails and goes back; while it is off the
ground she is drawn without that leg, and it is drawn separately as a
jointed limb in the room. It is black to the wrist and white below, and
the pads show when the paw is over you.

![The cat](../docs/img/train_cat.png)

`train_cat_card` (preview builds only) draws her alone at a chosen size
and attitude, which is how the picture above was made.

The eye follows a closed smooth curve through 15 points at a steady
28 cm a second, looks up a little under the tree and a good deal at the
cat, and glances her way on the approach. The route was checked on a
computer to pass no nearer than 8 cm to any present.

On the board a frame takes 20 to 29 ms, 31 at worst (the cat close up),
and none miss their slot.

### Five winter scenes (`effects_winter.c`)

| Animation | What it shows |
|---|---|
| `globe` | A snow globe on a wooden base: a cottage with lit windows, a fir tree with lights, and a lamp, under a glass dome. About every 20 seconds it is picked up and shaken |
| `frost` | A window seen from outside, with a candle on the sill and a tree's lights out of focus behind. Frost ferns grow across the glass, then the candle's warmth melts them away |
| `sweater` | A Christmas sweater being knitted: 16 x 16 stitches, made one at a time along the needle, in bands of reindeer, snowflakes, trees and hearts |
| `bauble` | A red glass ball hanging from a fir branch, turning slowly on its thread, with the room reflected in it |
| `aurora` | The northern lights over a log cabin in the snow, with pines, chimney smoke and now and then a shooting star |

![The five winter scenes](../docs/img/winter.png)

**Snow globe.** The 150 flakes are particles in water. A shake sets the
water turning and tumbling; each flake is dragged toward the speed of
the water where it is, plus its own slow sinking speed, and slides along
the glass when it reaches it. While the water is still turning a flake
cannot settle. Once it has calmed, a flake that lands on the roof, the
tree or the ground stays there, and fresh snow lies at most two flakes
deep. The next shake lifts it all again.

**Frost.** The frost is grown, not drawn. A crystal starts on the frame,
the four corners first, and its tip creeps across the glass, wandering
slightly. Every couple of pixels it puts out a side shoot at about 60
degrees, to the left and right in turn, and each shoot does the same on
a smaller scale. A tip stops when it meets ice that is already there, so
the ferns fit round one another and no two windows come out alike. Glass
next to a crystal mists over, and a fine rime creeps in from the frame.
The thaw spreads outward from the candle flame with a ragged edge, and
drops run down from it leaving clear tracks. One freeze and thaw takes
about 27 seconds, and the animation is given at least that long.

**Sweater.** Each stitch is a 4 x 4 pixel V of yarn: the left arm lit,
the right arm in its shadow, the hollow between them darker. The pattern
is a list of bands, each a few rows of text in the source, so it is easy
to change.

**Bauble.** For every pixel of the ball the firmware works out which way
a ray from the eye would bounce off a mirrored sphere, and looks up what
the room has in that direction: the window behind the viewer lands in
the middle, the fire to one side, the tree to the other, and the rest of
the room is squeezed in round the rim. The red glass colours what it
reflects, but lamps, flames and the window keep their own colours. The
painted band of snowflakes turns with the ball while the reflection
stays put, and the whole thing swings slightly.

**Northern lights.** Each of three curtains is a wavy line across the
sky with rays standing up from it, green at the foot and violet higher
up. The rays drift along the curtain and it brightens and fades in
patches. The snow, the cabin roof and the far hills take their colour
from the sky above them.

On the board these take 13 to 22 ms a frame (the bauble is the slowest),
so all five run at the full 28.8 frames a second.

### Eight stories and scenes (`effects_ski.c`, `effects_antics.c`, `effects_scenes.c`)

| Animation | What it shows | Length |
|---|---|---|
| `ski` | A ski run through the skier's goggles: off from the top at dusk, weaving through pines, round a polar bear that rears up, between a mother bear and her cub, over a jump, and in under the finish banner to a lit lodge | 46 s |
| `cats` | Two tuxedo cats, one slim and one round, watch a Christmas tree, spring into it one after the other, and bring it down; then both look out of the branches with their eyes shut in a smile | 26 s |
| `workshop` | The elves' workshop: one hammers a toy together, one paints it, one wraps it, and a belt carries the parcel to Santa's sack. A new toy every 8 seconds: train, teddy bear, drum | loops |
| `nativity` | The stable under the star: Mary, Joseph and the child; then the wise men, seen far off on the ridge before they walk in and kneel; then an ox, a donkey and sheep | 40 s |
| `football` | An elf holds a football for a reindeer to kick and whisks it away at the last moment; the reindeer sails into a snowbank | 16 s |
| `weights` | Elves lifting barbells whose plates are giant peppermints. A small one lifts 25, a middling one struggles 100 up, a burly one cannot shift 500, and the small one comes back and holds it up in one hand | 28 s |
| `cancan` | A can-can line in Santa hats on a little stage: an elf, a reindeer, a snowman, a polar bear, a penguin and a gingerbread man | 20 s |
| `sax` | A sax player with long curly hair at the microphone in a recording studio, the meters and tape reels going in the control room behind; the notes drift out short, or stretch as far as a long one is held | loops |

![Five moments from each of the eight](../docs/img/stories.png)

The slideshow keeps each story on screen for its whole length, whatever
the time per photo is set to.

**The ski run** is a flat sheet of snow in perspective: each row of the
picture is one distance down the hill, and trees, bears and the lodge
are flat cut-outs stood on it and drawn from the farthest to the
nearest. The skier follows a line fixed in advance and nothing is
planted on it, so the way is always clear. The trees that seem to be
dead ahead stand where he was heading a moment before he turned. The
picture leans into each bend, and he slows for the bears so that they
loom for longer.

**The figures** in the other seven are built from a few jointed parts
(`effects_figures.h`). A limb is given its two ends and its two lengths,
and the elbow or knee is put where they meet, so a hand can be told to
hold a hammer or a bar and the arm follows. Each story is a list of
times: every movement is a smooth ramp between two of them.

**The cats** use the fur of the cat who watches the toy train
(`effects_fur.h`). The tree is one function of two numbers, how far up
the trunk and how far to the side, so rocking it or laying it flat is
only a matter of asking that function about a turned point.

**Speed and size.** The seven figure scenes have time to spare, so
their two files are built for small size (`-Os`), with only the loops
that run over the whole picture built for speed; the Makefile says how.
That keeps the firmware at 325 KiB of the 512 KiB the chip holds. On the
board the slowest frame is 27 ms (the weightlifting, with its two big
peppermints) and the others 13 to 24 ms, so all eight run at the full
28.8 frames a second.

### Frame pacing

Every animation frame stays on the panel for a whole number of panel
refreshes, the same number each time: five, which is 34.7 ms or 28.8
frames a second. The frame is drawn and prepared out of sight, then put
up at its appointed refresh, so the interval between frames never
varies. Animations are told the true time step, so their speed does not
depend on it.

If a frame is ever too slow for its slot, the pace drops by one refresh
a frame (24, then 20.6 frames a second) and comes back up after a second
and a half of light frames. A steady slower pace looks smoother than a
faster one that stumbles.

On the board Scrooge's flight takes up to 30 ms a frame and Santa's ride
up to 26 ms, and neither misses a slot; the other animations take 13 ms
or less. `ledmatrix.py diag`
reports the slowest frame, missed slots and the current pace.
The particle maths uses the STM32's floating-point unit, so the firmware
is built with hard-float. All the animations share one 12 KiB block of
memory, since only one runs at a time.

None of the animation files has hardware access, and all also build on a computer:
`tools/effects_preview.sh` writes sample frames of every animation to
`docs/img/animations.png`.

The number of each animation is stored in flash, so new ones go at the
end of the list in `effects.h`.

## USB protocol

Request: `L M cmd arg(2) len(2) sum(2) payload`. Reply: `l m status len(2)
payload`. Numbers are little-endian; `sum` is the 16-bit sum of the
payload bytes. Commands are listed at the top of `main.c`.

The USB id is 1209:0001, the pid.codes id reserved for private testing.
