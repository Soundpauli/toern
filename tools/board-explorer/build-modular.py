"""Export the production modular DXF contours for the inside explorer.

Run with the housing CAD Python environment (ezdxf, shapely).
Panel coordinates stay in mm; the viewer maps XY to its horizontal X/-Z plane.
"""
import hashlib, json
from pathlib import Path

import ezdxf
from ezdxf.path import make_path
from shapely import set_precision
from shapely.geometry import LineString, Polygon
from shapely.ops import polygonize, unary_union

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / 'hardware/housing/modular'
NATIVE = json.loads((HERE / 'source/modular-fusion-lettering.json').read_text())
AUDIT = json.loads((SOURCE.parent / 'exports/ModularPanel/mount_update_result.json').read_text())


def filled_regions(paths):
    lines = [set_precision(LineString(p), .0001) for p in paths if len(p) > 1]
    regions = list(polygonize(unary_union(lines)))
    shells = [Polygon(p.exterior) for p in regions]
    # Polygonize also emits counters as separate faces. Keep alternating depths
    # so O/P/R and the logo's internal voids remain empty.
    return [{'outer': list(p.exterior.coords),
             'holes': [list(r.coords) for r in p.interiors]}
            for i, p in enumerate(regions)
            if sum(s.area > shells[i].area and s.covers(shells[i]) for s in shells) % 2 == 0]


def points(path):
    return [[round(p.x, 5), round(p.y, 5)] for p in path.flattening(.015)]


def plate(filename, expected_holes):
    doc = ezdxf.readfile(SOURCE / filename)
    cuts, engravings = [], []
    for entity in doc.modelspace():
        if entity.dxftype() == 'TEXT':
            text = next(t for t in NATIVE['texts'] if t['text'] == entity.dxf.text)
            native_bounds = next(t['bounds'] for t in AUDIT['texts'] if t['text'] == text['text'])
            pts = [p for path in text['paths'] for p in path]
            bounds = [min(p[0] for p in pts), min(p[1] for p in pts),
                      max(p[0] for p in pts), max(p[1] for p in pts)]
            # Preserve live Fusion placement; the earlier DXF audit verifies
            # glyph dimensions even if the native text anchor has moved.
            assert abs((bounds[2]-bounds[0])-(native_bounds[2]-native_bounds[0])) < .005, text['text']
            assert abs((bounds[3]-bounds[1])-(native_bounds[3]-native_bounds[1])) < .005, text['text']
            engravings.extend(text['paths'])
            continue
        paths = [make_path(entity)]
        for path in paths:
            pts = points(path)
            if entity.dxf.layer == 'SCHNITT':
                cuts.append(set_precision(LineString(pts), .0001))
            else:
                engravings.append(pts)
    regions = sorted(polygonize(unary_union(cuts)), key=lambda p: -p.area)
    outline = regions[0]
    assert len(outline.interiors) == expected_holes, (filename, len(outline.interiors))
    return {
        'outer': list(outline.exterior.coords),
        'holes': [list(r.coords) for r in outline.interiors],
        'engravings': engravings,
        'engravingFills': filled_regions(engravings) if engravings else [],
    }


spec = json.loads((SOURCE.parent / 'exports/ModularPanel/panel_spec.json').read_text())
for text in NATIVE['texts']:
    pts = [p for path in text['paths'] for p in path]
    center = [(min(p[i] for p in pts)+max(p[i] for p in pts))/2 for i in (0,1)]
    target = next(t for t in spec['labels'] if t['text']==text['text'])
    assert abs(center[0]-target['x']) < .002 and abs(center[1]-target['y']) < .002, text['text']
data = {
    'variant': 'modular', 'width': 182.5, 'height': 128.5, 'hp': 36,
    'source': 'hardware/housing/modular/{modular,modular_front}.dxf',
    'sourceFiles': {str((SOURCE / name).relative_to(HERE.parents[1])): hashlib.sha256((SOURCE / name).read_bytes()).hexdigest() for name in ['modular.dxf', 'modular_front.dxf']},
    'base': plate('modular.dxf', 27 if spec['matrix_cable_slot_merges_clamp'] else 28),
    'front': plate('modular_front.dxf', 4),
    'cover': spec['cover'], 'led': spec['led'],
    'matrixCableSlot': spec['matrix_cable_slot_mm'],
    'dinEdgeNotch': spec.get('din_edge_notch_mm'),
    'usbC': spec['usb_c_port'], 'usbMarkings': spec.get('usb_c_markings', []),
    'dinPort': spec['din_port'], 'frontplateBranding': spec.get('warft_branding'),
    'connectorFit': spec['connector_fit'],
    'mounts': spec['pcb_mount_holes'], 'clamps': spec['clamp_holes'],
    'pcbOrientation': {'rotation_axis': 'X', 'rotation_degrees': 180,
                       'flat_underside_faces_panel': True, 'components_face_case': True},
    'viewerStack': {'baseThickness': 2, 'standoffLength': 10, 'pcbUnderside': -12,
                    'matrixBottom': .4, 'matrixEmitter': 1.71,
                    'coverBottom': 2, 'coverThickness': 3.2, 'coverTop': 5.2,
                    'coverScrewLength': 10},
    'letteringSource': 'Fusion modular sketch · SketchText.asCurves() · 0.001 mm sampling',
}
out = HERE / 'assets/housing-modular.json'
out.write_text(json.dumps(data, separators=(',', ':')) + '\n')
print(f"Exported {out.name}: 36 HP, {len(data['base']['holes'])} base holes, {len(data['front']['holes'])} cover holes.")
