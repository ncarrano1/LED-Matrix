"""Print courtyard size and pad positions of footprints (run with KiCad's python)."""
import sys, pcbnew
FPDIR = '/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints'
def info(fpid, pads=True):
    lib, name = fpid.split(':')
    fp = pcbnew.FootprintLoad('%s/%s.pretty' % (FPDIR, lib), name)
    bb = fp.GetCourtyard(pcbnew.F_CrtYd).BBox() if fp.GetCourtyard(pcbnew.F_CrtYd).OutlineCount() else fp.GetBoundingBox(False)
    mm = pcbnew.ToMM
    print('%s\n   courtyard x %.2f..%.2f  y %.2f..%.2f  (%.2f x %.2f)' % (name, mm(bb.GetLeft()), mm(bb.GetRight()), mm(bb.GetTop()), mm(bb.GetBottom()), mm(bb.GetWidth()), mm(bb.GetHeight())))
    if pads:
        s = []
        for p in fp.Pads():
            d = p.GetDrillSize()
            s.append('%s(%.2f,%.2f %0.2fx%0.2f%s)' % (p.GetNumber(), mm(p.GetPosition().x), mm(p.GetPosition().y), mm(p.GetSize(pcbnew.F_Cu).x), mm(p.GetSize(pcbnew.F_Cu).y), ' d%.2fx%.2f' % (mm(d.x), mm(d.y)) if d.x else ''))
        print('   ' + ' '.join(s[:60]))
for a in sys.argv[1:]:
    info(a, True)
