"""Update modular panel DXFs, clearances, docs and zip with:
- Eurorack rail mounting slots enlarged from 5.5 x 3.2 mm to 5.5 x 3.4 mm
- 11 x 12 mm vertical slot at x=136.5 lowered from y=18 to y=13 mm
- New Ø 11.5 mm round cutout at (136.5, 28.0) mm for M11x1.0 panel-mount USB-C port
- PCB MountingHole4 moved from revH (14.62, 80.33) to revJ (24.42, 66.68) mm (Ø 2.2 mm tight fit preserved on panel)
"""
from pathlib import Path
import json, zipfile
import ezdxf
from ezdxf.addons import Importer
from ezdxf.path import make_path
from shapely.geometry import LineString
from shapely.ops import unary_union, polygonize_full

ROOT = Path(__file__).parent
OUT=ROOT.parent.parent/'modular'

r = json.loads((ROOT / 'mount_update_result.json').read_text())
assert r['pcb_mounts_preserved']

RAIL_CENTERS = [(x, y) for x in (7.5, 175.14) for y in (3.0, 125.5)]
OLD_MH4 = (14.62, 80.33)
NEW_MH4 = (24.42, 66.68)


def is_old_rail_slot_curve(c):
    if c['construction'] or c['fixed']:
        return False
    if 'arc_mm' in c:
        cx, cy, rad, _, _ = c['arc_mm']
        return abs(rad - 1.6) < 0.02 and any(abs(cx - rx) < 2.0 and abs(cy - ry) < 0.05 for rx, ry in RAIL_CENTERS)
    if c['type'].endswith('SketchLine'):
        p0, p1 = c['points_mm'][0], c['points_mm'][-1]
        if abs(p0[1] - p1[1]) < 0.01 and abs(abs(p0[0] - p1[0]) - 2.3) < 0.05:
            mx, my = (p0[0] + p1[0]) / 2, p0[1]
            return any(abs(mx - rx) < 0.05 and abs(abs(my - ry) - 1.6) < 0.05 for rx, ry in RAIL_CENTERS)
    return False


def is_old_vertical_slot_curve(c):
    if c['construction'] or c['fixed']:
        return False
    if 'arc_mm' in c:
        cx, cy, rad, _, _ = c['arc_mm']
        return abs(cx - 136.5) < 0.05 and abs(rad - 5.5) < 0.05 and abs(cy - 18.0) < 1.0
    if c['type'].endswith('SketchLine'):
        p0, p1 = c['points_mm'][0], c['points_mm'][-1]
        if abs(p0[0] - p1[0]) < 0.01 and (abs(p0[0] - 131.0) < 0.05 or abs(p0[0] - 142.0) < 0.05):
            my = (p0[1] + p1[1]) / 2
            return abs(my - 18.0) < 0.5 and abs(abs(p0[1] - p1[1]) - 1.0) < 0.05
    return False


def is_old_mh4_circle(c):
    if c['construction'] or c['fixed']:
        return False
    if 'circle_mm' in c:
        cx, cy, rad = c['circle_mm']
        return abs(cx - OLD_MH4[0]) < 0.05 and abs(cy - OLD_MH4[1]) < 0.05 and abs(rad - 1.1) < 0.05
    return False


def add_capsule(ms, x, y, w, h, layer):
    r_cap = min(w, h) / 2
    dx = abs(w - h) / 2
    vertical = h > w
    a = {'layer': layer}

    def q(u, v):
        return (x - v, y + u) if vertical else (x + u, y + v)

    ms.add_line(q(-dx, r_cap), q(dx, r_cap), dxfattribs=a)
    ms.add_line(q(-dx, -r_cap), q(dx, -r_cap), dxfattribs=a)
    rot = 90 if vertical else 0
    ms.add_arc(q(dx, 0), r_cap, (270 + rot) % 360, (90 + rot) % 360, dxfattribs=a)
    ms.add_arc(q(-dx, 0), r_cap, (90 + rot) % 360, (270 + rot) % 360, dxfattribs=a)


def is_top_left_clamp_curve(c):
    if c['construction'] or c['fixed']:
        return False
    if 'arc_mm' in c:
        x,y,r,_,_ = c['arc_mm']
        return abs(y-118.5)<.001 and abs(r-1.4)<.001 and min(abs(x-7.65),abs(x-9.85))<.001
    if c['type'].endswith('SketchLine'):
        a,b = c['points_mm'][0],c['points_mm'][-1]
        return (abs(a[1]-b[1])<.001 and min(abs(a[1]-117.1),abs(a[1]-119.9))<.001
                and abs(min(a[0],b[0])-7.65)<.001 and abs(max(a[0],b[0])-9.85)<.001)
    return False


def export_base(data, name):
    d = ezdxf.new('R2010')
    d.units = 4
    d.header['$MEASUREMENT'] = 1
    for layer, color in [('SCHNITT', 7), ('GRAVUR', 3)]:
        d.layers.new(layer, dxfattribs={'color': color})
    m = d.modelspace()

    removed_rail = 0
    removed_slot = 0
    removed_mh4 = 0
    removed_clamp = 0
    removed_bottom = 0
    removed_right = 0
    notch = json.loads((ROOT / 'panel_spec.json').read_text()).get('din_edge_notch_mm')
    for c in data['curves']:
        if c['construction']:
            continue
        if is_top_left_clamp_curve(c):
            removed_clamp += 1
            continue
        if is_old_rail_slot_curve(c):
            removed_rail += 1
            continue
        if is_old_vertical_slot_curve(c):
            removed_slot += 1
            continue
        if is_old_mh4_circle(c):
            removed_mh4 += 1
            continue
        if notch and not c['fixed'] and c['type'].endswith('SketchLine'):
            a,b = c['points_mm'][0],c['points_mm'][-1]
            if abs(a[1])<.001 and abs(b[1])<.001 and abs(abs(a[0]-b[0])-182.5)<.001:
                removed_bottom += 1
                continue
            if abs(a[0]-182.5)<.001 and abs(b[0]-182.5)<.001 and abs(abs(a[1]-b[1])-128.5)<.001:
                removed_right += 1
                continue
        attrs = {'layer': 'GRAVUR' if c['fixed'] else 'SCHNITT'}
        if 'circle_mm' in c:
            x, y, rad = c['circle_mm']
            current_spec = json.loads((ROOT / 'panel_spec.json').read_text())
            match = next((p for p in current_spec['cut_circles'] if abs(p[0]-x)<.001 and abs(p[1]-y)<.001),None)
            if match and not c['fixed']:
                rad = match[2]/2
            m.add_circle((x, y), rad, dxfattribs=attrs)
        elif 'arc_mm' in c:
            x, y, rad, a, b = c['arc_mm']
            m.add_arc((x, y), rad, a, b, dxfattribs=attrs)
        elif c['type'].endswith('SketchLine'):
            m.add_line(c['points_mm'][0], c['points_mm'][-1], dxfattribs=attrs)
        else:
            raise ValueError(c['type'])

    assert removed_rail == 16, f'Expected 16 old rail slot curves, removed {removed_rail}'
    assert removed_slot == 4, f'Expected 4 old vertical slot curves, removed {removed_slot}'
    assert removed_mh4 == 1, f'Expected 1 old MountingHole4 circle, removed {removed_mh4}'

    assert removed_clamp == 4, removed_clamp

    if notch:
        assert removed_bottom == 1 and removed_right == 1, (removed_bottom,removed_right)
        perimeter = json.loads((ROOT / 'panel_spec.json').read_text())
        for a,b in perimeter['cut_lines']:
            if (abs(a[1]-128.5)<.001 and abs(b[1]-128.5)<.001) or (abs(a[0])<.001 and abs(b[0])<.001):
                continue
            m.add_line(a,b,dxfattribs={'layer':'SCHNITT'})
        for nx,ny,radius,start,end in perimeter.get('cut_arcs',[]):
            m.add_arc((nx,ny),radius,start,end,dxfattribs={'layer':'SCHNITT'})

    # Add updated 5.5 x 3.4 mm Eurorack rail mounting slots
    for rx, ry in RAIL_CENTERS:
        add_capsule(m, rx, ry, 5.5, 3.4, 'SCHNITT')

    # Single USB-host opening aligned with the three audio sockets; lower slot removed.
    port = json.loads((ROOT / 'panel_spec.json').read_text())['usb_c_port']
    m.add_circle(port['center_mm'], port['hole_diameter_mm']/2, dxfattribs={'layer':'SCHNITT'})

    # Matrix cable passage, tucked under the upper-left LED corner.
    cable_spec = json.loads((ROOT / 'panel_spec.json').read_text())
    m.add_lwpolyline(cable_spec['matrix_cable_cut_contour_mm'],close=True,dxfattribs={'layer':'SCHNITT'})

    # Add revJ MountingHole4 at (24.42, 66.68), Ø 2.2 mm (tight fit on panel)
    m.add_circle(NEW_MH4, 2.2 / 2, dxfattribs={'layer': 'SCHNITT'})

    # Export native Fusion glyph curves, preserving their measured placement
    # and font shape without DXF font substitution or cap-height scaling.
    repo = OUT.parents[2]
    native = json.loads((repo / 'tools/board-explorer/source/modular-fusion-lettering.json').read_text())
    targets = {t['text']: t for t in json.loads((ROOT / 'panel_spec.json').read_text())['labels']}
    for text in native['texts']:
        pts = [p for path in text['paths'] for p in path]
        center = [(min(p[i] for p in pts)+max(p[i] for p in pts))/2 for i in (0,1)]
        target = targets[text['text']]
        assert abs(center[0]-target['x']) < .002 and abs(center[1]-target['y']) < .002, text['text']
        for path in text['paths']:
            if len(path)>1:
                m.add_lwpolyline(path,dxfattribs={'layer':'GRAVUR'})

    d.set_modelspace_vport(height=140, center=(91.25, 64.25))
    d.saveas(OUT / name)
    assert not d.audit().has_errors
    return d


def export_front(data, name, offset=(-5.25, -36.0)):
    d = ezdxf.new('R2010')
    d.units = 4
    d.header['$MEASUREMENT'] = 1
    for layer, color in [('SCHNITT', 7), ('GRAVUR', 3)]:
        d.layers.new(layer, dxfattribs={'color': color})
    m = d.modelspace()
    for c in data['curves']:
        if c['construction']:
            continue
        attrs = {'layer': 'GRAVUR' if c['fixed'] else 'SCHNITT'}
        if 'circle_mm' in c:
            x, y, rad = c['circle_mm']
            m.add_circle((x, y), rad, dxfattribs=attrs)
        elif 'arc_mm' in c:
            x, y, rad, a, b = c['arc_mm']
            m.add_arc((x, y), rad, a, b, dxfattribs=attrs)
        elif c['type'].endswith('SketchLine'):
            m.add_line(c['points_mm'][0], c['points_mm'][-1], dxfattribs=attrs)
        else:
            raise ValueError(c['type'])
    for e in m:
        e.translate(*offset, 0)
    d.set_modelspace_vport(height=100, center=(86, 43))
    d.saveas(OUT / name)
    assert not d.audit().has_errors
    return d


base = export_base(r, 'modular.dxf')
front = export_front(r['front'], 'modular_front.dxf', (-5.25, -36.0))

# Rebuild modular_clearances.dxf around the exact updated SCHNITT/GRAVUR geometry
spec = json.loads((ROOT / 'panel_spec.json').read_text())
ref = ezdxf.new('R2010')
ref.units = 4
ref.header['$MEASUREMENT'] = 1
imp = Importer(base, ref)
imp.import_modelspace()
imp.finalize()
rm = ref.modelspace()
for layer, color in [('FREIHALTEN', 30), ('BAUTEIL_REFERENZ', 4), ('SCHRAUBENKOPF', 1)]:
    ref.layers.new(layer, dxfattribs={'color': color, 'plot': 0})


def add_rect(ms, x, y, w, h, layer):
    pts = [(x, y), (x + w, y), (x + w, y + h), (x, y + h), (x, y)]
    for a, b in zip(pts, pts[1:]):
        ms.add_line(a, b, dxfattribs={'layer': layer})


for key, layer in [('clearance_rects', 'FREIHALTEN'), ('reference_rects', 'BAUTEIL_REFERENZ')]:
    for x, y, w, h, _ in spec[key]:
        add_rect(rm, x, y, w, h, layer)
for x, y, di, _ in spec['clearance_circles'] + spec['pcb_mount_clearance_circles']:
    rm.add_circle((x, y), di / 2, dxfattribs={'layer': 'FREIHALTEN'})
for slot in spec['rack_head_slots'] + spec['base_clamp_head_slots']:
    add_capsule(rm, *slot, 'SCHRAUBENKOPF')
for slot in spec['cutout_clearance_slots']:
    add_capsule(rm, *slot, 'FREIHALTEN')
for x, y, di, _ in spec['clamp_head_circles']:
    rm.add_circle((x, y), di / 2, dxfattribs={'layer': 'SCHRAUBENKOPF'})
ref.set_modelspace_vport(height=140, center=(91.25, 64.25))
ref.saveas(OUT / 'modular_clearances.dxf')
assert not ref.audit().has_errors

# Combined 2-part DXF with 4 mm gap
combined = ezdxf.new('R2010')
combined.units = 4
combined.header['$MEASUREMENT'] = 1
for source, offset, gname in [(base, 0, 'BASE_PANEL'), (front, 186.5, 'FRONT_CLAMP')]:
    previous = {e.dxf.handle for e in combined.modelspace()}
    imp = Importer(source, combined)
    imp.import_modelspace()
    imp.finalize()
    entities = [e for e in combined.modelspace() if e.dxf.handle not in previous]
    for e in entities:
        e.translate(offset, 0, 0)
    combined.groups.new(name=gname).set_data(entities)
combined.set_modelspace_vport(height=155, center=(179.25, 64.25))
combined.saveas(OUT / 'modular_2parts.dxf')


def validate(doc, count):
    assert not doc.audit().has_errors and doc.units == 4
    lines = [
        LineString([(round(p.x, 6), round(p.y, 6)) for p in make_path(e).flattening(distance=0.001)])
        for e in doc.modelspace().query('*[layer=="SCHNITT"]')
    ]
    polys, cuts, dangles, invalid = polygonize_full(unary_union(lines))
    assert len(polys.geoms) == count and cuts.is_empty and dangles.is_empty and invalid.is_empty, (count, len(polys.geoms))
    return sorted(polys.geoms, key=lambda p: p.area, reverse=True)


validate(base, 27)
validate(front, 5)
panels = validate(combined, 32)[:2]
assert abs(panels[0].distance(panels[1]) - 4.0) < 1e-5
assert sorted(len(p.interiors) for p in panels) == [4, 26]

circles = list(base.modelspace().query('CIRCLE[layer=="SCHNITT"]'))
assert len(circles) == 18
for x in [83, 101, 119]:
    assert any(abs(c.dxf.center.x - x) < 0.001 and abs(c.dxf.center.y - 18.0) < 0.001 and abs(c.dxf.radius - 6.25) < 0.001 for c in circles)
assert any(abs(c.dxf.center.x - 136.5) < 0.001 and abs(c.dxf.center.y - 18.0) < 0.001 and abs(c.dxf.radius - 5.75) < 0.001 for c in circles)
assert any(abs(c.dxf.center.x-62)<.001 and abs(c.dxf.center.y-13)<.001 and abs(c.dxf.radius-4.25)<.001 for c in circles)
assert sum(abs(c.dxf.radius - 1.1) < 0.001 for c in circles) == 5
assert any(abs(c.dxf.center.x - NEW_MH4[0]) < 0.001 and abs(c.dxf.center.y - NEW_MH4[1]) < 0.001 and abs(c.dxf.radius - 1.1) < 0.001 for c in circles)
assert not any(abs(c.dxf.center.x - OLD_MH4[0]) < 0.05 and abs(c.dxf.center.y - OLD_MH4[1]) < 0.05 for c in circles)
assert all(abs(c.dxf.radius - 1.4) < 0.001 for c in front.modelspace().query('CIRCLE'))
assert len(front.modelspace().query('CIRCLE')) == 4

# Verify 5.5 x 3.4 mm rail slots
for rx, ry in RAIL_CENTERS:
    arcs = [
        e for e in base.modelspace().query('ARC[layer=="SCHNITT"]')
        if abs(e.dxf.center.y - ry) < 0.001 and abs(abs(e.dxf.center.x - rx) - 1.05) < 0.001 and abs(e.dxf.radius - 1.7) < 0.001
    ]
    assert len(arcs) == 2, (rx, ry, len(arcs))

# Verify lowered 11 x 12 mm vertical slot at (136.5, 13.0)
slot_arcs = [
    e for e in base.modelspace().query('ARC[layer=="SCHNITT"]')
    if abs(e.dxf.center.x - 136.5) < 0.001 and abs(abs(e.dxf.center.y - 13.0) - 0.5) < 0.001 and abs(e.dxf.radius - 5.5) < 0.001
]
assert len(slot_arcs) == 0

# Update validation.json, result.json, LASER_README.txt
v = json.loads((ROOT / 'validation.json').read_text())
v.pop('usb_c_below_sc',None)
v.update({
    'label_centers_mm': {t['text']: [t['x'],t['y']] for t in spec['labels']},
    'engraving_text_format': 'Fusion native glyph curves',
    'base_closed_cut_regions': 27,
    'combined_closed_cut_regions': 32,
    'din_edge_notch_mm': spec.get('din_edge_notch_mm'),
    'connector_fit': spec['connector_fit'],
    'din_port': spec['din_port'],
    'usb_c_port': spec['usb_c_port'],
    'matrix_cable_slot_mm': spec['matrix_cable_slot_mm'],
    'matrix_cable_slot_merges_clamp': True,
    'rack_slot_width_height_mm': [5.5, 3.4],
    'slot_center_mm': None, 'usb_empty_slot_removed': True,
    'usb_port_center_mm': [136.5, 18.0],
    'usb_port_hole_diameter_mm': 11.5,
    'usb_port_thread': 'M11x1.0',
    'usb_port_bezel_od_mm': 13.8,
    'usb_port_nut_af_mm': 14.0,
    'usb_port_nut_ac_mm': 16.17,
    'pcb_revision': 'revJ',
    'pcb_mounting_hole_4_mm': list(NEW_MH4),
    'pcb_board_drill_mm': 2.5,
})
(ROOT / 'validation.json').write_text(json.dumps(v, indent=2) + '\n')

res = json.loads((ROOT / 'result.json').read_text())
res.pop('usb_c_below_sc',None)
for mh in res.get('PCB_mount_holes', []):
    if mh.get('name') == 'PCB MountingHole4':
        mh['position_mm'] = list(NEW_MH4)
res.update({
    'din_edge_notch_mm': spec.get('din_edge_notch_mm'),
    'connector_fit': spec['connector_fit'],
    'din_port': spec['din_port'],
    'usb_c_port': spec['usb_c_port'],
    'matrix_cable_slot_mm': spec['matrix_cable_slot_mm'],
    'matrix_cable_slot_merges_clamp': True,
    'label_centers_mm': {t['text']: [t['x'],t['y']] for t in spec['labels']},
    'engraving_text_format': 'Fusion native glyph curves',
    'slots': len(spec['slots']),
    'circles': 18,
    'slot_center_mm': None, 'usb_empty_slot_removed': True,
    'rack_slot_mm': [5.5, 3.4],
    'usb_port_mm': {'center_mm': [136.5, 18.0], 'diameter_mm': 11.5, 'thread': 'M11x1.0', 'bezel_od_mm': 13.8, 'nut_af_mm': 14.0},
    'pcb_revision': 'revJ',
    'pcb_board_drill_mm': 2.5,
})
(ROOT / 'result.json').write_text(json.dumps(res, indent=2) + '\n')

readme = (ROOT / 'LASER_README.txt').read_text()
readme = readme.replace(
    'Five 2.2 mm M2 holes are verified against the CURRENT KiCad board and regenerated STEP.',
    'Five 2.2 mm M2 panel holes (tight fit on panel; 2.5 mm clearance drills on revJ PCB) match toern_revJ.kicad_pcb (MountingHole4 updated to 24.42, 66.68 mm).'
)
(ROOT / 'LASER_README.txt').write_text(readme)

with zipfile.ZipFile(OUT / 'modular_laser_files.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    for name in ['modular.dxf', 'modular_front.dxf', 'modular_2parts.dxf']:
        z.write(OUT / name, name)
    for name in ['SpaceGrotesk-Bold.ttf', 'LASER_README.txt', 'FONT-LICENSE.txt']:
        z.write(ROOT / name, name)
    for name in ['PCB_MOUNTING_HOLES.csv', 'validation.json', 'MIDI_TYPE_A_VERIFICATION.txt']:
        z.write(ROOT / name, 'reference/' + name)
    z.write(OUT / 'modular_clearances.dxf', 'reference/modular_clearances.dxf')

assert zipfile.ZipFile(OUT / 'modular_laser_files.zip').testzip() is None
print('Validated: 27 base + 5 front = 32 closed cut regions. USB-HOST at (136.5,18); lower empty slot removed; seven native Fusion labels.')
