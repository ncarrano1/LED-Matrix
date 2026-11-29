"""Fabrication outputs for JLCPCB. Run with KiCad's Python:

  .../python3 tools/fab.py

Writes into ./fab:
  gerbers/                       Gerber and Excellon files
  led_matrix_driver_gerbers.zip  the same, zipped for upload
  bom_jlcpcb.csv                 Comment, Designator, Footprint, LCSC Part #
  cpl_jlcpcb.csv                 Designator, Val, Package, Mid X, Mid Y, Rotation, Layer
  cpl_check.txt                  rotation used for every polarised and multi-pin part
"""
import os, sys, csv, subprocess, zipfile, shutil, re
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pcbnew
from pcbnew import ToMM

PRJ = os.path.dirname(HERE)
PCB = os.path.join(PRJ, 'led_matrix_driver.kicad_pcb')
FAB = os.path.join(PRJ, 'fab')
CLI = '/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli'

# Rotation to add to KiCad's angle so the part sits right in JLCPCB's library
# orientation. Each value was worked out by comparing pad positions of the KiCad
# footprint with JLCPCB's own footprint for the LCSC part (source: JLCEDA/EasyEDA
# Official Library, https://easyeda.com, https://lceda.cn/). See docs/cpl_rotations.md.
ROT_OFFSET = [
    (r'^QFN-48', 270), (r'^SOIC-8_5\.3', 270), (r'^SOIC-8_3\.9', 270), (r'^TSSOP-20', 270),
    (r'^SOT-223', 180), (r'^SOT-23-6', 270), (r'^IDC-Header_2x08', 270), (r'^PinHeader_2x05_P1\.27mm', 270),
    (r'^CP_Elec_8x10', 180),
    (r'^CP_EIA-3528', 0), (r'^LED_0805', 0), (r'^USB_C_Receptacle_HRO', 0), (r'^JST_VH_B4P', 0),
    (r'^BarrelJack', 0), (r'^SW_Push', 0), (r'^Fuse_2920', 0), (r'^Crystal_SMD_5032', 0),
    (r'^[RCL]_0[68]0[35]', 0),
]
# Where JLCPCB's footprint puts one reference pad, in mm from its own centre (x right, y down),
# and which KiCad pad that is. Used to prove each CPL rotation: rotate this point by the CPL
# angle, add the CPL position, and it must land on the real pad on the board.
JLC_REF_PAD = {
    'U1': ('1', -2.75, 3.45), 'U2': ('1', -1.91, 3.53), 'U3': ('1', -2.93, 2.87), 'U4': ('1', -2.93, 2.87),
    'U5': ('1', 2.97, 2.30), 'U6': ('1', -0.95, 1.15), 'Q1': ('1', -1.91, 2.68), 'J3': ('1', -8.89, 1.27),
    'P1': ('1', -2.54, 1.85), 'J2': ('1', -5.94, 0.0), 'J1': ('1', 3.0, -2.35), 'J4': ('A1', -3.20, -2.47),
    'C1': ('1', 3.29, 0.0), 'C2': ('1', 3.29, 0.0), 'C8': ('1', -1.86, 0.0),
    'D1': ('1', -1.05, 0.0), 'D2': ('1', -1.05, 0.0),      # KiCad pad 1 = cathode = JLCPCB pad 2
    'SW1': ('1', -3.0, -1.85), 'SW2': ('1', -3.0, -1.85), 'SW3': ('1', -3.0, -1.85),
}
POLAR = re.compile(r'^(U|Q|D|J|P|SW|Y|F)\d+$|^C(1|2|8)$')


def offset(fpname):
    for pat, off in ROT_OFFSET:
        if re.search(pat, fpname):
            return off
    raise KeyError('no rotation rule for footprint ' + fpname)


def gerbers():
    out = os.path.join(FAB, 'gerbers')
    shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
    layers = 'F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts'
    subprocess.run([CLI, 'pcb', 'export', 'gerbers', '-o', out + '/', '-l', layers, '--subtract-soldermask',
                    '--no-x2', '--no-netlist', '--check-zones', PCB], check=True, capture_output=True)
    subprocess.run([CLI, 'pcb', 'export', 'drill', '-o', out + '/', '--format', 'excellon', '--drill-origin', 'absolute',
                    '--excellon-zeros-format', 'decimal', '--excellon-oval-format', 'alternate', '-u', 'mm',
                    '--excellon-separate-th', '--generate-map', '--map-format', 'gerberx2', PCB],
                   check=True, capture_output=True)
    for f in os.listdir(out):
        if f.endswith('.gbrjob'):
            os.remove(os.path.join(out, f))
    z = os.path.join(FAB, 'led_matrix_driver_gerbers.zip')
    with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED) as zf:
        for f in sorted(os.listdir(out)):
            zf.write(os.path.join(out, f), f)
    return sorted(os.listdir(out))


def field(fp, name):
    for f in fp.GetFields():
        if f.GetName() == name:
            return f.GetText()
    return ''


def natural(ref):
    m = re.match(r'([A-Za-z]+)(\d+)', ref)
    return (m.group(1), int(m.group(2)))


def bom_cpl():
    b = pcbnew.LoadBoard(PCB)
    groups = {}
    rows = []
    check = []
    for fp in b.GetFootprints():
        ref = fp.GetReference()
        lcsc = field(fp, 'LCSC')
        if not lcsc:                     # test pads and mounting holes: nothing to assemble
            continue
        name = str(fp.GetFPID().GetLibItemName())
        key = (name, lcsc)
        groups.setdefault(key, []).append((ref, fp.GetValue(), field(fp, 'MPN')))
        # centre of the pads' bounding box (JLCPCB places by footprint centre, not KiCad's anchor)
        xs, ys = [], []
        for p in fp.Pads():
            bb = p.GetBoundingBox()
            xs += [bb.GetLeft(), bb.GetRight()]; ys += [bb.GetTop(), bb.GetBottom()]
        cx, cy = ToMM((min(xs) + max(xs)) / 2), ToMM((min(ys) + max(ys)) / 2)
        krot = fp.GetOrientationDegrees() % 360
        off = offset(name)
        rot = (krot + off) % 360
        rows.append((ref, fp.GetValue(), name, cx, -cy, rot, 'top'))
        if POLAR.match(ref):
            verdict = 'not checked (no polarity)'
            if ref in JLC_REF_PAD:
                import math
                pn, jx, jy = JLC_REF_PAD[ref]
                t = math.radians(rot)
                px = cx + jx * math.cos(t) + jy * math.sin(t)
                py = cy - jx * math.sin(t) + jy * math.cos(t)
                d = min(math.hypot(ToMM(p.GetPosition().x) - px, ToMM(p.GetPosition().y) - py)
                        for p in fp.Pads() if p.GetNumber() == pn)
                verdict = 'OK (pad %s within %.2f mm)' % (pn, d) if d < 1.0 else 'MISMATCH %.2f mm' % d
            check.append((ref, fp.GetValue(), name, krot, off, rot, field(fp, 'MPN'), lcsc, verdict))
    with open(os.path.join(FAB, 'bom_jlcpcb.csv'), 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #'])
        for (name, lcsc), items in sorted(groups.items(), key=lambda kv: natural(sorted((i[0] for i in kv[1]), key=natural)[0])):
            vals = {i[1] for i in items}
            comment = vals.pop() if len(vals) == 1 else items[0][2]      # same part, different labels: use the part number
            w.writerow([comment, ','.join(sorted((i[0] for i in items), key=natural)), name, lcsc])
    with open(os.path.join(FAB, 'cpl_jlcpcb.csv'), 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Designator', 'Val', 'Package', 'Mid X', 'Mid Y', 'Rotation', 'Layer'])
        for r in sorted(rows, key=lambda r: natural(r[0])):
            w.writerow([r[0], r[1], r[2], '%.4fmm' % r[3], '%.4fmm' % r[4], '%g' % r[5], r[6]])
    with open(os.path.join(FAB, 'cpl_check.txt'), 'w') as f:
        f.write('Ref    Part                     LCSC       KiCad angle  offset  CPL rotation  Check against JLCPCB footprint\n')
        for c in sorted(check, key=lambda c: natural(c[0])):
            f.write('%-6s %-24s %-10s %8g %8g %10g      %s\n' % (c[0], c[6][:24], c[7], c[3], c[4], c[5], c[8]))
    return len(rows), len(groups), check


if __name__ == '__main__':
    os.makedirs(FAB, exist_ok=True)
    files = gerbers()
    n, g, check = bom_cpl()
    print('gerber/drill files:', files)
    print('placed parts in CPL:', n, ' BOM lines:', g)
