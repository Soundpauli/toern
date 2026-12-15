"""Compare rendered housing cuts and engraving to the current manufacturing DXFs.

Run with the CAD environment (ezdxf, shapely). The tolerance covers tessellation
and coordinate rounding only; the JSON also records exact source-file hashes.
"""
from pathlib import Path
import hashlib, json
import ezdxf
from ezdxf.path import make_path
from shapely import affinity
from shapely.geometry import LineString, Polygon
from shapely.ops import unary_union

SOURCE=Path(__file__).resolve().parents[1]
REPO=SOURCE.parents[1]
TOLERANCE=.02

def expected(path,layer):
    doc=ezdxf.readfile(path)
    return unary_union([LineString([(p.x,p.y) for p in make_path(e).flattening(.0005)]) for e in doc.modelspace() if e.dxf.layer==layer])

def check(path,shapes,engravings):
    for layer,actual in [('SCHNITT',unary_union([p.boundary for p in shapes])),('GRAVUR',unary_union(engravings))]:
        target=expected(path,layer)
        if actual.is_empty and target.is_empty:continue
        deviation=actual.hausdorff_distance(target)
        assert deviation<TOLERANCE,(str(path),layer,deviation)
        print(f'{path.name} {layer}: maximum deviation {deviation:.4f} mm')

for name in ['housing-32_16.json','housing-modular.json']:
    asset=SOURCE/'assets'/name
    data=json.loads(asset.read_text())
    assert data.get('sourceFiles'),f'Missing source hashes: {asset}'
    for path,digest in data['sourceFiles'].items():
        assert hashlib.sha256((REPO/path).read_bytes()).hexdigest()==digest,f'Regenerate {asset.name} after changing {path}'
    if 'plates' in data:
        grouped={}
        for p in data['plates']:
            part=Polygon(p['outer'],p['holes'])
            surface=unary_union([Polygon(r['outer'],r['holes']) for r in p['surface']])
            pockets=unary_union([Polygon(r['outer'],r['holes']) for r in p['engravingPockets']])
            assert surface.union(pockets).symmetric_difference(part).area<.01,f'Stale surface/holes on {p["id"]}'
            cuts,engr=grouped.setdefault(p['sourceFile'],([],[]))
            x,y=p['dxfOrigin'];cuts.append(affinity.translate(part,x,y))
            engr.extend(LineString([(a+x,b+y) for a,b in line]) for line in p['engravings'])
        for path,(cuts,engr) in grouped.items():check(REPO/path,cuts,engr)
        assert len(data['plates'])==8
    else:
        for key,file in [('base','modular.dxf'),('front','modular_front.dxf')]:
            p=data[key]
            check(REPO/'hardware/housing/modular'/file,[Polygon(p['outer'],p['holes'])],[LineString(line) for line in p['engravings']])
print('Desktop and modular housing geometry, surface cutouts and source hashes match the current DXFs.')
