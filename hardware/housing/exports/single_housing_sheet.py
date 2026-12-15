"""Build the verified one-housing cutting layout from the current desktop DXFs.

The stored plan minimizes stock area using rectangular part envelopes, 90°
rotations, 4 mm gaps/margins and whole-millimetre order dimensions. Contours
and engraving are copied from the original DXFs without tessellating them.
"""
from pathlib import Path
import hashlib, importlib.util, json, math
import ezdxf
from ezdxf.math import Matrix44
from ezdxf.path import make_path
from shapely import affinity
from shapely.geometry import LineString,Polygon,box
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

ROOT=Path(__file__).resolve().parents[3]
HOUSING=ROOT/'hardware/housing'
OUT=HOUSING/'32_16/production/TOERN_32_16_1set'

def main():
    spec=importlib.util.spec_from_file_location('housing',ROOT/'tools/board-explorer/build-housing.py')
    housing=importlib.util.module_from_spec(spec);spec.loader.exec_module(housing)
    parts=housing.extract_parts();plan=json.loads(OUT.with_suffix('.json').read_text())
    assert {p['name'] for p in plan['parts']}==set(parts)
    plan['optimization_model']='Rectangular part envelopes rounded up to 0.1 mm, 90 degree rotation, whole-mm stock sizes; not interlocking polygon nesting.'
    doc=ezdxf.new('R2010');doc.units=4;doc.header['$MEASUREMENT']=1
    for name,color in [('SCHNITT',7),('GRAVUR',3)]:doc.layers.new(name,dxfattribs={'color':color})
    msp=doc.modelspace();polygons=[];sources={};assigned=set();plot={'SCHNITT':[],'GRAVUR':[]}
    for item in plan['parts']:
        part=parts[item['name']]
        for axis in ['width','height']:assert abs(part[axis]-item[axis+'_mm'])<.001,item['name']
        path=ROOT/part['sourceFile']
        sources.setdefault(path,ezdxf.readfile(path))
        ox,oy=part['dxfOrigin'];original=affinity.translate(Polygon(part['outer']),ox,oy)
        angle=item['rotation_deg'];turned=affinity.rotate(original,angle,origin=(0,0));x0,y0,_,_=turned.bounds
        dx=item['x_mm']-x0;dy=item['y_mm']-y0
        polygons.append(affinity.translate(turned,dx,dy))
        matrix=Matrix44.chain(Matrix44.z_rotate(math.radians(angle)),Matrix44.translate(dx,dy,0))
        for entity in sources[path].modelspace():
            line=LineString([(p.x,p.y) for p in make_path(entity).flattening(.001)])
            if not original.buffer(.01).covers(line):continue
            key=(path,entity.dxf.handle);assert key not in assigned,key;assigned.add(key)
            copied=entity.copy();copied.transform(matrix);msp.add_entity(copied)
            plot[copied.dxf.layer].append([(p.x,p.y) for p in make_path(copied).flattening(.01)])
    assert len(assigned)==sum(len(d.modelspace()) for d in sources.values()),'Unassigned or duplicated source entities'
    width,height=plan['width_mm'],plan['height_mm'];boundary=box(0,0,width,height)
    clearance=min(p.distance(q) for i,p in enumerate(polygons) for q in polygons[i+1:])
    margin=min(boundary.exterior.distance(p) for p in polygons)
    assert all(boundary.covers(p) for p in polygons)
    assert clearance>=plan['gap_mm']-.002 and margin>=plan['margin_mm']-.002,(clearance,margin)
    doc.set_modelspace_vport(height=height+20,center=(width/2,height/2));doc.saveas(OUT.with_suffix('.dxf'))
    assert not ezdxf.readfile(OUT.with_suffix('.dxf')).audit().has_errors
    plan.update({'sheet_thickness_mm':3,'part_count':8,'actual_min_part_clearance_mm':clearance,'actual_min_edge_margin_mm':margin,'dxf_audit_errors':0,'sourceFiles':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sources},'dxf_sha256':hashlib.sha256(OUT.with_suffix('.dxf').read_bytes()).hexdigest()})
    OUT.with_suffix('.json').write_text(json.dumps(plan,indent=2)+'\n')
    fig,ax=plt.subplots(figsize=(10,7.2),layout='constrained')
    ax.add_patch(plt.Rectangle((0,0),width,height,facecolor='#f4f4f2',edgecolor='#999',lw=.8))
    for layer,color in [('SCHNITT','#202426'),('GRAVUR','#498475')]:ax.add_collection(LineCollection(plot[layer],colors=color,linewidths=.55))
    ax.set(xlim=(-6,width+6),ylim=(-6,height+6),xlabel='mm',ylabel='mm',title=f'TŒRN 32×16 · one full housing · {width} × {height} × 3 mm\n8 parts · 4 mm spacing · 4 mm edge margin')
    ax.set_aspect('equal');ax.grid(alpha=.12);fig.savefig(OUT.with_suffix('.png'),dpi=150);plt.close(fig)
    print(f'Validated one-set layout: {width} × {height} mm, eight parts, {clearance:.3f} mm part gap / {margin:.3f} mm margin.')

if __name__=='__main__':main()
