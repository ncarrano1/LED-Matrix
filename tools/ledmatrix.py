#!/usr/bin/env python3
"""Talk to the led_matrix_driver board over USB.

  ledmatrix.py info                     firmware, photo count, settings
  ledmatrix.py upload a.jpg b.heic dir  crop to a square, shrink to 64x64, store and show (folders are searched)
  ledmatrix.py list                     slots that hold a photo
  ledmatrix.py show N                   jump to slot N ("test" for the test pattern)
  ledmatrix.py delete N [N ...]         remove photos
  ledmatrix.py clear                    remove every photo
  ledmatrix.py interval SECONDS         time per photo
  ledmatrix.py brightness PERCENT       0 to 100
  ledmatrix.py flip none|x|y|xy         mirror the picture if it comes out the wrong way round
  ledmatrix.py balance R G B            strength of each colour, 1 to 100 (100 100 100 = no change)
  ledmatrix.py compare a.jpg            store the same photo in every style, to compare on the panel
  ledmatrix.py preview a.jpg out.png    the same comparison as a picture file, without the board

Put --style natural|plain|vivid|soft first to choose how photos are converted (default natural):
  ledmatrix.py --style vivid upload a.jpg
  ledmatrix.py live a.jpg               show a picture for a minute without storing it
  ledmatrix.py download N out.png       read a stored photo back
  ledmatrix.py dfu                      restart the board into its USB loader, ready for a firmware update
  ledmatrix.py diag                     flash chip status and clock source

Run it with the project's Python:  tools/.venv/bin/python tools/ledmatrix.py ...
Needs pyserial and Pillow. The 5 V supply must be on: USB does not power the board.
"""
import struct, sys, time
import serial
from serial.tools import list_ports

VID, PID = 0x1209, 0x0001
IMG_BYTES = 64 * 64 * 3
INFO, WRITE, DELETE, CLEAR, SET, SHOW, LIVE, READ, LIST, DIAG, DFU = range(1, 12)
ERRORS = {1: 'unknown command', 2: 'bad argument', 3: 'no free slot', 5: 'the flash chip did not store the photo',
          4: 'data damaged on the way'}


def find_port():
    ports = [p for p in list_ports.comports() if p.vid == VID and p.pid == PID]
    if not ports:
        sys.exit('No led_matrix_driver board found. Is the 5 V supply on and the USB cable a data cable?')
    dev = ports[0].device
    return dev.replace('/dev/tty.', '/dev/cu.')       # macOS: the cu. device does not wait for a modem signal


class Board:
    def __init__(self):
        self.s = serial.Serial(find_port(), 115200, timeout=10)
        self.s.reset_input_buffer()

    def cmd(self, c, arg=0, payload=b''):
        self.s.write(b'LM' + struct.pack('<BHHH', c, arg, len(payload), sum(payload) & 0xFFFF) + payload)
        self.s.flush()
        h = self.s.read(5)
        if len(h) != 5 or h[:2] != b'lm':
            sys.exit('The board did not answer (got %r).' % h)
        status, n = h[2], h[3] | (h[4] << 8)
        data = self.s.read(n)
        if len(data) != n:
            sys.exit('The board stopped answering part-way.')
        if status:
            sys.exit('The board refused: ' + ERRORS.get(status, 'error %d' % status))
        return data

    def info(self):
        d = self.cmd(INFO)
        v, nslots, used, interval, bright, flip = struct.unpack('<HHHHBB', d[:10])
        cur = struct.unpack('<H', d[13:15])[0]
        bal = tuple(d[15:18]) if len(d) >= 18 else (100, 100, 100)
        return dict(version='%d.%d' % (v >> 8, v & 255), slots=nslots, photos=used, interval=interval, brightness=bright,
                    flip=flip, balance=bal, flash_id='%02X%02X%02X' % tuple(d[10:13]), current=None if cur == 0xFFFF else cur)


IMAGE_TYPES = ('.jpg', '.jpeg', '.png', '.heic', '.heif', '.gif', '.bmp', '.tif', '.tiff', '.webp')


def expand(paths):
    """Files as given; folders become the pictures inside them."""
    import os
    out = []
    for p in paths:
        if os.path.isdir(p):
            for root, _, names in sorted(os.walk(p)):
                out += [os.path.join(root, n) for n in sorted(names) if n.lower().endswith(IMAGE_TYPES) and not n.startswith('.')]
        else:
            out.append(p)
    return out


STYLES = ('natural', 'plain', 'vivid', 'soft')
STYLE = 'natural'


def load(path, style=None):
    """Read a picture, crop it to a centred square, shrink it to 64x64. Returns 12288 bytes of sRGB.

    plain    straight shrink (what firmware 1.0 uploads looked like)
    natural  shrink in linear light, so bright details keep their weight, then sharpen slightly (default)
    vivid    natural, with more contrast and colour
    soft     natural, without the sharpening and with a little less colour
    """
    import os, subprocess, tempfile
    import numpy as np
    from PIL import Image, ImageOps, ImageFilter, ImageEnhance
    style = style or STYLE
    try:
        im = Image.open(path)
        im.load()
    except Exception:
        # iPhone photos are usually HEIC, which Pillow cannot read; macOS's own converter can
        tmp = os.path.join(tempfile.mkdtemp(), 'converted.jpg')
        r = subprocess.run(['sips', '-s', 'format', 'jpeg', path, '--out', tmp], capture_output=True)
        if r.returncode != 0 or not os.path.exists(tmp):
            raise ValueError('not a picture this tool can read')
        im = Image.open(tmp)
    im = ImageOps.exif_transpose(im).convert('RGB')
    side = min(im.size)
    left, top = (im.width - side) // 2, (im.height - side) // 2
    im = im.crop((left, top, left + side, top + side))
    if style == 'plain':
        return im.resize((64, 64), Image.LANCZOS).tobytes()
    if side > 1024:                                   # plenty for a 64x64 result, and keeps the next step quick
        im = im.resize((1024, 1024), Image.BOX)
    # average the light itself, not the sRGB code values: otherwise small bright things come out too dark
    a = np.asarray(im, dtype=np.float32) / 255.0
    lin = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
    # plain area averaging: a sharper filter rings in linear light and leaves black specks next to highlights
    chans = [np.asarray(Image.fromarray(np.ascontiguousarray(lin[:, :, c])).resize((64, 64), Image.BOX)) for c in range(3)]
    lin = np.clip(np.stack(chans, axis=2), 0.0, 1.0)
    a = np.where(lin <= 0.0031308, lin * 12.92, 1.055 * lin ** (1 / 2.4) - 0.055)
    im = Image.fromarray((np.clip(a, 0, 1) * 255.0 + 0.5).astype(np.uint8))
    if style != 'soft':
        im = im.filter(ImageFilter.UnsharpMask(radius=0.7, percent=45 if style == 'natural' else 80, threshold=0))
    if style == 'vivid':
        im = ImageEnhance.Color(ImageEnhance.Contrast(im).enhance(1.15)).enhance(1.25)
    if style == 'soft':
        im = ImageEnhance.Color(im).enhance(0.85)
    return im.tobytes()


def used_slots(b):
    return [i for i, v in enumerate(b.cmd(LIST)) if v]


def main(a):
    global STYLE
    if len(a) >= 2 and a[0] == '--style' and a[1] in STYLES:
        STYLE = a[1]; a = a[2:]
    if not a or a[0] in ('-h', '--help', 'help'):
        print(__doc__); return
    c = a[0]
    b = None if c == 'preview' else Board()
    if c == 'info':
        i = b.info()
        print('firmware %(version)s, flash id %(flash_id)s' % i)
        print('%(photos)d photos stored, room for %(slots)d' % i)
        print('%(interval)d s per photo, brightness %(brightness)d %%,' % i,
              'flip ' + {0: 'none', 1: 'x', 2: 'y', 3: 'xy'}[i['flip']])
        print('colour balance: red %d %%, green %d %%, blue %d %%' % i['balance'])
        print('showing', 'the test pattern' if i['current'] is None else 'slot %d' % i['current'])
    elif c == 'upload':
        import os
        done, skipped = 0, []
        for path in expand(a[1:]):
            try:
                data = load(path)
            except Exception as e:
                skipped.append('%s (%s)' % (os.path.basename(path), e)); continue
            slot = struct.unpack('<H', b.cmd(WRITE, 0xFFFF, data))[0]
            print('%s -> slot %d' % (os.path.basename(path), slot))
            done += 1
            time.sleep(0.4)                           # the board fades to the new photo before it listens again
        print('%d photo%s uploaded.' % (done, '' if done == 1 else 's'))
        if skipped:
            print('Skipped: ' + '; '.join(skipped))
        if not done:
            sys.exit(1)
    elif c == 'live':
        b.cmd(LIVE, 0, load(a[1]))
    elif c == 'list':
        print('slots with a photo:', ' '.join(map(str, used_slots(b))) or 'none')
    elif c == 'show':
        b.cmd(SHOW, 0xFFFF if a[1] == 'test' else int(a[1]))
    elif c == 'delete':
        for s in a[1:]:
            b.cmd(DELETE, int(s)); time.sleep(0.4)
    elif c == 'clear':
        b.cmd(CLEAR)
    elif c == 'interval':
        b.cmd(SET, 1, struct.pack('<H', int(a[1])))
    elif c == 'brightness':
        b.cmd(SET, 2, struct.pack('<H', int(a[1])))
    elif c == 'flip':
        b.cmd(SET, 3, struct.pack('<H', {'none': 0, 'x': 1, 'y': 2, 'xy': 3}[a[1]]))
    elif c == 'download':
        from PIL import Image
        Image.frombytes('RGB', (64, 64), b.cmd(READ, int(a[1]))).save(a[2])
    elif c == 'balance':
        r, g, bl = (int(x) for x in a[1:4])
        b.cmd(SET, 4, bytes([r, g, bl]))
    elif c == 'compare':
        for st in STYLES:
            slot = struct.unpack('<H', b.cmd(WRITE, 0xFFFF, load(a[1], st)))[0]
            print('%-8s -> slot %d' % (st, slot))
            time.sleep(0.4)
        print('Step through them with the USER button, or "show N".')
    elif c == 'preview':
        from PIL import Image
        sheet = Image.new('RGB', (64 * len(STYLES) * 6, 64 * 6))
        for k, st in enumerate(STYLES):
            sheet.paste(Image.frombytes('RGB', (64, 64), load(a[1], st)).resize((384, 384), Image.NEAREST), (384 * k, 0))
        sheet.save(a[2])
        print('left to right:', ', '.join(STYLES))
        return
    elif c == 'diag':
        d = b.cmd(DIAG)
        print('flash status registers: %02X %02X %02X; crystal %s' % (d[0], d[1], d[2], 'running' if d[3] else 'NOT running'))
    elif c == 'dfu':
        b.cmd(DFU)
        print('The board is restarting into its USB loader. Now run: make -C firmware dfu')
    else:
        sys.exit('Unknown command. Run with no arguments for help.')


if __name__ == '__main__':
    main(sys.argv[1:])
