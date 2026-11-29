"""Write JLCPCB 2-layer design rules and the net classes into the project file."""
import json, os
p = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'led_matrix_driver.kicad_pro')
j = json.load(open(p))
ds = j.setdefault('board', {}).setdefault('design_settings', {})
r = ds.setdefault('rules', {})
# JLCPCB standard 2-layer, 1 oz: 0.127 mm track/space, 0.3 mm via drill,
# 0.13 mm annular ring, 0.3 mm copper to routed edge. Set a little above the limits.
r.update({'min_clearance': 0.15, 'min_track_width': 0.15, 'min_via_diameter': 0.6,
          'min_through_hole_diameter': 0.3, 'min_via_annular_width': 0.15, 'min_hole_clearance': 0.25,
          'min_hole_to_hole': 0.5, 'min_copper_edge_clearance': 0.3, 'min_silk_clearance': 0.0,
          'min_text_height': 0.8, 'min_text_thickness': 0.12, 'min_connection': 0.15})
base = dict(bus_width=12, diff_pair_gap=0.25, diff_pair_via_gap=0.25, diff_pair_width=0.2, line_style=0,
            microvia_diameter=0.3, microvia_drill=0.1, pcb_color='rgba(0, 0, 0, 0.000)',
            schematic_color='rgba(0, 0, 0, 0.000)', tuning_profile='', wire_width=6)
def cls(name, width, clr, via, drill, prio):
    d = dict(base); d.update(name=name, track_width=width, clearance=clr, via_diameter=via, via_drill=drill, priority=prio)
    return d
ns = j.setdefault('net_settings', {})
ns['classes'] = [cls('Default', 0.2, 0.2, 0.6, 0.3, 2147483647),
                 cls('Power5V', 0.4, 0.25, 0.8, 0.4, 0),
                 cls('Power3V3', 0.3, 0.2, 0.6, 0.3, 1),
                 cls('USB', 0.2, 0.2, 0.6, 0.3, 2)]
ns['netclass_patterns'] = [
    {'netclass': 'Power5V', 'pattern': '+5V'}, {'netclass': 'Power5V', 'pattern': '*VIN'},
    {'netclass': 'Power5V', 'pattern': '*VIN_F'},
    {'netclass': 'Power3V3', 'pattern': '+3V3'}, {'netclass': 'Power3V3', 'pattern': '*VDDA'},
    {'netclass': 'USB', 'pattern': '*USB_D?'}, {'netclass': 'USB', 'pattern': '*D+'}, {'netclass': 'USB', 'pattern': '*D-'},
    {'netclass': 'USB', 'pattern': '*VBUS'}]
json.dump(j, open(p, 'w'), indent=2)
print('rules and net classes written')
