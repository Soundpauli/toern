"""Generate 3D housing plate geometry for board-explorer from the current 32_16 + COMMON sketches.

Reads the current manufacturing DXFs directly: hardware/housing/32_16/{32_16,COMMON}.dxf
and emits tools/board-explorer/assets/housing-32_16.json in KiCad revJ PCB coordinates (mm):
  X: left -> right along the 160 mm PCB edge (X_pcb in [30.98, 190.98])
  Y: vertical height above PCB bottom (PCB occupies Y in [0.0, 1.595])
  Z: front (LED matrix) -> back (audio jacks; PCB occupies Z in [25.04, 96.00])
"""
import hashlib, json, math
import ezdxf
from ezdxf.path import make_path
from pathlib import Path
from shapely.geometry import LineString, Polygon
from shapely.ops import polygonize, unary_union

HERE = Path(__file__).resolve().parent
OUT = HERE / 'assets/housing-32_16.json'
DXF_SOURCE = HERE.parents[1] / 'hardware/housing/32_16'
DXF_FILES = [DXF_SOURCE / name for name in ['COMMON.dxf', '32_16.dxf']]

THICKNESS = 3.2
# Exact enclosure origin in KiCad revJ mm space, verified to <= 0.2 mm against all 19 connectors/encoders:
X_MIN = 28.000       # box X in [28.000, 194.000] (166 mm, centered on ENC1..ENC4 at X=111.00)
Y_BOT = -5.525       # bottom plate outer face (top face at -2.325; USB-C center at Y=3.175; 6.35 jacks at Y=10.075)
Z_BACK = 99.560      # back wall outer face (box Z in [-66.440, 99.560]; J4/J33 exact to 0.00 mm)


def sample_curve(c, max_arc_step=0.18):
    t = c['type']
    if t == 'Line3D':
        return [c['start'][:2], c['end'][:2]]
    if t in ('Arc3D', 'Circle3D'):
        cx, cy = c['center'][:2]
        r = c['radius']
        if t == 'Circle3D':
            n = max(20, min(64, int(math.ceil(2 * math.pi * r / max_arc_step))))
            return [(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n + 1)]
        a = math.atan2(c['start'][1] - cy, c['start'][0] - cx)
        b = math.atan2(c['end'][1] - cy, c['end'][0] - cx)
        if c['normal'][2] > 0:
            b = a + (b - a) % (2 * math.pi)
        else:
            b = a - ((a - b) % (2 * math.pi))
        n = max(6, min(32, int(math.ceil(abs(b - a) * r / max_arc_step))))
        return [(cx + r * math.cos(a + (b - a) * k / n), cy + r * math.sin(a + (b - a) * k / n)) for k in range(n + 1)]
    return [p[:2] for p in c['points']]


def round_pts(pts, close=False):
    out = []
    for x, y in pts:
        rx, ry = round(float(x), 3), round(float(y), 3)
        if not out or abs(out[-1][0] - rx) > 1e-4 or abs(out[-1][1] - ry) > 1e-4:
            out.append([rx, ry])
    if close and len(out) > 2 and abs(out[0][0] - out[-1][0]) < 1e-4 and abs(out[0][1] - out[-1][1]) < 1e-4:
        out.pop()
    return out


def engraving_regions(polylines, tolerance=0.06):
    """Stitch the same engraving loops used by the viewer, preserving counters."""
    loops, segments = [], []
    for path in polylines:
        if len(path) >= 4 and math.dist(path[0], path[-1]) < tolerance:
            loops.append(path[:-1])
        elif len(path) >= 2:
            segments.append(path[:])
    while segments:
        chain = segments.pop(0)
        changed = True
        while changed:
            changed = False
            for i, segment in enumerate(segments):
                if math.dist(chain[-1], segment[0]) < tolerance:
                    chain += segment[1:]
                elif math.dist(chain[-1], segment[-1]) < tolerance:
                    chain += segment[-2::-1]
                elif math.dist(chain[0], segment[-1]) < tolerance:
                    chain = segment[:-1] + chain
                elif math.dist(chain[0], segment[0]) < tolerance:
                    chain = segment[:0:-1] + chain
                else:
                    continue
                segments.pop(i)
                changed = True
                break
        if len(chain) >= 4 and math.dist(chain[0], chain[-1]) < tolerance:
            loops.append(chain[:-1])
    polygons = sorted((Polygon(loop).buffer(0) for loop in loops), key=lambda p: -p.area)
    regions = []
    for i, polygon in enumerate(polygons):
        if polygon.is_empty or polygon.area < 1e-4:
            continue
        depth = sum(parent.covers(polygon) for parent in polygons[:i])
        if depth % 2 == 0:
            children = [child for child in polygons[i + 1:] if polygon.covers(child)
                        and sum(parent.covers(child) for parent in polygons[:i + 1]) == depth + 1
                        and not any(mid.covers(child) and polygon.covers(mid) and mid.area > child.area
                                    for mid in polygons[i + 1:] if mid is not child)]
            regions.append(polygon.difference(unary_union(children)))
    return unary_union(regions)


def polygon_records(geometry):
    if geometry.is_empty:
        return []
    polygons = [geometry] if geometry.geom_type == 'Polygon' else list(geometry.geoms)
    return [{'outer': round_pts(p.exterior.coords, close=True),
             'holes': [round_pts(ring.coords, close=True) for ring in p.interiors]}
            for p in polygons if p.geom_type == 'Polygon' and p.area > 1e-5]


def extract_parts():
    extracted = {}
    for path in DXF_FILES:
        doc = ezdxf.readfile(path)
        assert doc.units == 4 and not doc.audit().has_errors, str(path)
        s = {'name': path.stem}
        cut_lines, engr = [], []
        for entity in doc.modelspace():
            assert entity.dxf.layer in ('SCHNITT', 'GRAVUR'), entity.dxf.layer
            points = [(round(p.x, 5), round(p.y, 5)) for p in make_path(entity).flattening(distance=.003)]
            if entity.dxf.layer == 'SCHNITT':
                cut_lines.append(LineString(points))
            else:
                engr.append(points)
        polys = list(polygonize(unary_union(cut_lines)))
        shells = [Polygon(p.exterior) for p in polys]
        outers = [p for p in shells if not any(q.area > p.area + 0.01 and q.buffer(0.001).covers(p) for q in shells)]
        for i, p in enumerate(sorted(outers, key=lambda g: (g.bounds[1], g.bounds[0]))):
            name = f'{s["name"]}_{i + 1}'
            x0, y0, x1, y1 = p.bounds
            holes = [h for h in shells if h is not p and p.buffer(0.001).covers(h)]
            # Normalize local 2D coordinates to [0..W] x [0..H]
            outer_2d = round_pts([(x - x0, y - y0) for x, y in p.exterior.coords], close=True)
            holes_2d = [round_pts([(x - x0, y - y0) for x, y in h.exterior.coords], close=True) for h in holes]
            engr_2d = []
            for raw in engr:
                ls = LineString([(round(x, 5), round(y, 5)) for x, y in raw])
                if p.buffer(0.01).covers(ls):
                    ep = round_pts([(x - x0, y - y0) for x, y in raw], close=False)
                    if len(ep) >= 2:
                        engr_2d.append(ep)
            plate_region = Polygon(outer_2d, holes_2d)
            # Endpoints are rounded to 0.001 mm. A wider stitching tolerance
            # prematurely closes short arcs in small symbols such as SUN rays.
            pockets = engraving_regions(engr_2d, tolerance=0.002).intersection(plate_region)
            surface = plate_region.difference(pockets)
            assert abs(surface.area + pockets.area - plate_region.area) < 1e-5
            extracted[name] = {
                'name': name,
                'sourceFile': str(path.relative_to(HERE.parents[1])),
                'dxfOrigin': [x0, y0],
                'width': round(x1 - x0, 3),
                'height': round(y1 - y0, 3),
                'outer': outer_2d,
                'holes': holes_2d,
                'engravings': engr_2d,
                'engravingPockets': polygon_records(pockets),
                'surface': polygon_records(surface),
            }
    return extracted


def build():
    parts = extract_parts()

    # Exact diagonal bevel basis from 32_16_5 notch: outer face from (u=72.00, h=27.80) -> (u=81.80, h=15.00)
    du, dh = 9.80, -12.80
    bevel_len = math.hypot(du, dh)
    tu, th = du / bevel_len, dh / bevel_len          # unit vector along bevel height (top -> bottom-front)
    nu_in, nh_in = -0.7940, -0.6079                  # unit inward normal (thickness goes inward from outer face)
    # In world coords: u = Z_BACK - Z => Z = Z_BACK - u, Y = Y_BOT + h
    # Let plate local +u = X (0..166), local +v = bevel top-to-bottom (0..16.10), local +w = extrusion inward (0..3.2)
    # Wait: check handedness!
    #   ex = (1, 0, 0)
    #   ey = (0, th, -tu)   -> as local v increases (0 -> 16.10), Y decreases (th < 0), Z decreases (-tu < 0)
    #   ez = ex x ey = (0, tu, th) = (0, +0.6079, -0.7940) -> points UP-FRONT (OUTWARD)!
    # So if we extrude along +ez from the INNER face (or start at outer face and extrude -ez),
    # let's start at INNER face: p_inner = p_outer + 3.2 * (0, nh_in, -nu_in) = (0, -0.6079*3.2, +0.7940*3.2)
    # Check: p_inner + 3.2 * ez = p_outer + 3.2*(0, -0.6079+0.6079, +0.7940-0.7940) = p_outer! Exact right-handed basis!
    p_bevel_outer_top = [X_MIN, Y_BOT + 27.80, Z_BACK - 72.00]
    p_bevel_inner_top = [
        p_bevel_outer_top[0],
        p_bevel_outer_top[1] - THICKNESS * tu,
        p_bevel_outer_top[2] + THICKNESS * (-th),
    ]
    # Wait: check ez = (0, +tu, +th) = (0, +0.6079, -0.7940)?
    # Check cross((1,0,0), (0, th, -tu)) = (0, -(-tu), th) = (0, +tu, +th)!
    #Wait: th = -0.7940, tu = +0.6079 => ez = (0, +0.6079, -0.7940): Y increases, Z decreases (UP and FRONT = OUTWARD!)
    # So p_inner = p_outer - THICKNESS * ez = (X_MIN, Y_BOT + 27.80 - 3.2*0.6079, Z_BACK - 72.00 + 3.2*0.7940)
    # Check u_inner = Z_BACK - Z_inner = 72.00 - 3.2*0.7940 = 69.46 (matches 32_16_5 vertex 69.49!)
    # Check h_inner = Y_inner - Y_BOT = 27.80 - 3.2*0.6079 = 25.85 (matches 32_16_5 vertex 25.89!)
    p_bevel_inner_top = [
        X_MIN,
        Y_BOT + 27.80 - THICKNESS * tu,
        Z_BACK - 72.00 - THICKNESS * th,
    ]

    # Define right-handed 3D basis (origin, ux, uy, uz) for each plate:
    # World(u, v, w) = origin + u * ux + v * uy + w * uz, where (u, v) is 2D plate coord and w in [0, THICKNESS].
    # Engraved outer face is at w = THICKNESS (when outerNormal == +1) or w = 0 (when outerNormal == -1).
    placements = [
        {
            'id': '32_16_1',
            'label': 'Bottom plate',
            # u in [0,166] -> X in [28,194]; v in [0,166] -> Z in [99.56, -66.44]; w in [0,3.2] -> Y in [Y_BOT, Y_BOT+3.2]
            # Check ux x uy = (1,0,0) x (0,0,-1) = (0, 1, 0) = +Y (right-handed!)
            'origin': [X_MIN, Y_BOT, Z_BACK],
            'ux': [1, 0, 0],
            'uy': [0, 0, -1],
            'uz': [0, 1, 0],
            'engraveW': 0.0,
        },
        {
            'id': 'COMMON_1',
            'label': 'Top control deck',
            # u in [0,72] -> Z in [99.56, 27.56] (back->front); v in [0,166] -> X in [194, 28] (right->left so TŒRN reads L->R!)
            # Check ux x uy = (0,0,-1) x (-1,0,0) = (0, +1, 0) = +Y!
            'origin': [X_MIN + 166.0, Y_BOT + 31.0 - THICKNESS, Z_BACK],
            'ux': [0, 0, -1],
            'uy': [-1, 0, 0],
            'uz': [0, 1, 0],
            'engraveW': THICKNESS,
        },
        {
            'id': '32_16_2',
            'label': 'LED matrix cover',
            # u in [0,84.2] -> Z in [-66.44, 17.76] (front->back); v in [0,166] -> X in [28, 194]
            # Check ux x uy = (0,0,1) x (1,0,0) = (0, +1, 0) = +Y!
            'origin': [X_MIN, Y_BOT + 13.90 - THICKNESS, Z_BACK - 166.0],
            'ux': [0, 0, 1],
            'uy': [1, 0, 0],
            'uz': [0, 1, 0],
            'engraveW': THICKNESS,
        },
        {
            'id': '32_16_5',
            'label': 'Left wall (Phones / Dual USB-C / Line Out)',
            # u in [0,166] -> Z in [99.56, -66.44]; v in [0,31] -> Y in [Y_BOT+31, Y_BOT] (wall is 180-deg flipped in DXF!)
            # Check ux x uy = (0,0,-1) x (0,-1,0) = (-1, 0, 0) = -X (OUTWARD!)
            # Start at inner face X = X_MIN + 3.2, extrude along -X to outer face X = X_MIN!
            'origin': [X_MIN + THICKNESS, Y_BOT + 31.0, Z_BACK],
            'ux': [0, 0, -1],
            'uy': [0, -1, 0],
            'uz': [-1, 0, 0],
            'engraveW': THICKNESS,
        },
        {
            'id': '32_16_4',
            'label': 'Right wall (MIDI / Sync / Power)',
            # Mirror of 32_16_5: u in [0,166] -> Z in [-66.44, 99.56] (front->back); v in [0,31] -> Y in [Y_BOT+31, Y_BOT]
            # Check ux x uy = (0,0,1) x (0,-1,0) = (+1, 0, 0) = +X (OUTWARD!)
            # Start at inner face X = X_MIN + 166 - 3.2, extrude along +X to outer face X = X_MIN + 166!
            'origin': [X_MIN + 166.0 - THICKNESS, Y_BOT + 31.0, Z_BACK - 166.0],
            'ux': [0, 0, 1],
            'uy': [0, -1, 0],
            'uz': [1, 0, 0],
            'engraveW': THICKNESS,
        },
        {
            'id': '32_16_3',
            'label': 'Back wall (SD / Mic / Line In)',
            # u in [0,166.4] -> X in [27.80, 194.20] (centered at X=111.00); v in [0,31] -> Y in [Y_BOT, Y_BOT+31]
            # Check ux x uy = (1,0,0) x (0,1,0) = (0, 0, +1) = +Z (OUTWARD!)
            # Start at inner face Z = Z_BACK - 3.2, extrude along +Z to outer face Z = Z_BACK!
            'origin': [X_MIN - 0.20, Y_BOT, Z_BACK - THICKNESS],
            'ux': [1, 0, 0],
            'uy': [0, 1, 0],
            'uz': [0, 0, 1],
            'engraveW': THICKNESS,
        },
        {
            'id': 'COMMON_3',
            'label': 'Front wall',
            # u in [0,160] -> X in [191.00, 31.00] (between inner faces of side walls); v in [0,13.92] -> Y in [Y_BOT, Y_BOT+13.92]
            # Check ux x uy = (-1,0,0) x (0,1,0) = (0, 0, -1) = -Z (OUTWARD!)
            # Start at inner face Z = Z_BACK - 166.0 + 3.2, extrude along -Z to outer face Z = Z_BACK - 166.0!
            'origin': [X_MIN + 163.0, Y_BOT, Z_BACK - 166.0 + THICKNESS],
            'ux': [-1, 0, 0],
            'uy': [0, 1, 0],
            'uz': [0, 0, -1],
            'engraveW': THICKNESS,
        },
        {
            'id': 'COMMON_2',
            'label': 'Angled bezel',
            # u in [0,166] -> X in [28,194]; v in [0,16.1] -> down-front slope; w in [0,3.2] -> outward normal
            'origin': [round(v, 4) for v in p_bevel_inner_top],
            'ux': [1, 0, 0],
            'uy': [0, round(th, 6), round(-tu, 6)],
            'uz': [0, round(tu, 6), round(th, 6)],
            'engraveW': THICKNESS,
        },
    ]

    plates = []
    for pl in placements:
        src = parts[pl['id']]
        plates.append({
            **pl,
            'sourceFile': src['sourceFile'],
            'dxfOrigin': src['dxfOrigin'],
            'width': src['width'],
            'height': src['height'],
            'outer': src['outer'],
            'holes': src['holes'],
            'engravings': src['engravings'],
            'engravingPockets': src['engravingPockets'],
            'surface': src['surface'],
        })

    payload = {
        'variant': '32_16',
        'thickness': THICKNESS,
        'engravingDepth': 0.2,
        'source': 'hardware/housing/32_16/{32_16,COMMON}.dxf',
        'sourceFiles': {str(p.relative_to(HERE.parents[1])): hashlib.sha256(p.read_bytes()).hexdigest() for p in DXF_FILES},
        'plates': plates,
    }
    OUT.write_text(json.dumps(payload, separators=(',', ':')))
    print(f'Wrote {OUT} ({OUT.stat().st_size / 1024:.1f} KB, {len(plates)} plates, {sum(len(p["holes"]) for p in plates)} cutouts, {sum(len(p["engravings"]) for p in plates)} engraving paths)')


if __name__ == '__main__':
    build()
