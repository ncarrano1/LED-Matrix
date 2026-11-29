"""Print pad positions (board mm) for given refs: pads.py U1 U2 ..."""
import sys, os, pcbnew
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import placement as P
b = pcbnew.LoadBoard(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'led_matrix_driver.kicad_pcb'))
mm = pcbnew.ToMM
for ref in sys.argv[1:]:
    fp = b.FindFootprintByReference(ref)
    bb = fp.GetCourtyard(pcbnew.F_CrtYd).BBox()
    print('%s courtyard x %.2f..%.2f y %.2f..%.2f' % (ref, mm(bb.GetLeft()) - P.ORIGIN[0], mm(bb.GetRight()) - P.ORIGIN[0], mm(bb.GetTop()) - P.ORIGIN[1], mm(bb.GetBottom()) - P.ORIGIN[1]))
    print('   ' + '  '.join('%s:%s(%.2f,%.2f)' % (p.GetNumber(), p.GetNetname().split('/')[-1], mm(p.GetPosition().x) - P.ORIGIN[0], mm(p.GetPosition().y) - P.ORIGIN[1]) for p in fp.Pads()))
