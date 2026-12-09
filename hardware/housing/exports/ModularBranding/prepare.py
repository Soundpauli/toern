"""Prepare current modular geometry, native lettering and centred branding for Fusion."""
from pathlib import Path
import json,zipfile,hashlib,runpy
import ezdxf
from ezdxf.addons import Importer
from ezdxf.path import make_path
from shapely.geometry import LineString,Polygon
from shapely.ops import polygonize,unary_union

HERE=Path(__file__).parent
HOUSING=HERE.parents[1]
REPO=HOUSING.parents[1]
VIEW=REPO/'tools/board-explorer'
spec=json.loads((HOUSING/'exports/ModularPanel/panel_spec.json').read_text())
brand=json.loads((VIEW/'assets/minimal-logo.json').read_text())['warft']
scale=.62;left=(spec['cover'][0]-brand['height']*scale)/2;top=spec['cover'][1]+spec['cover'][3]
regions=[{'outer':[[left+y*scale,top-x*scale] for x,y in r['outer']], 'holes':[[[left+y*scale,top-x*scale] for x,y in h] for h in r['holes']]} for r in brand['regions']]
for filename in ['modular.dxf','modular_clearances.dxf']:
 p=HOUSING/'modular'/filename;doc=ezdxf.readfile(p)
 if 'TOERN_BRANDING' not in doc.appids:doc.appids.add('TOERN_BRANDING')
 ms=doc.modelspace()
 for e in list(ms):
  if e.has_xdata('TOERN_BRANDING'):ms.delete_entity(e)
 for r in regions:
  for ring in [r['outer'],*r['holes']]:
   e=ms.add_lwpolyline(ring[:-1] if ring[0]==ring[-1] else ring,close=True,dxfattribs={'layer':'GRAVUR'})
   e.set_xdata('TOERN_BRANDING',[(1000,'warft_labs frontplate')])
 doc.saveas(p)
spec['warft_branding']={'source':'native COMMON_3 outlines','rotation_cw_degrees':90,'scale':scale,'bounds_mm':[left,top-brand['width']*scale,left+brand['height']*scale,top],'frontplate_edge_clearance_mm':left,'matrix_cover_edge_clearance_mm':left,'regions':regions}
spec['stack_mm']={'base_z':[-2,0],'LED_reference_z':[.4,1.71],'front_cover_z':[2,5.2],'pcb_underside_z':-12,'pcb_standoff_length_mm':10,'matrix_cover_material':'PLEXIGLAS LED Black & White II 9H04 SC','thicknesses_are_visualisation_only':False}
(HOUSING/'exports/ModularPanel/panel_spec.json').write_text(json.dumps(spec,indent=2)+'\n')
# Rebuild the combined production sheets from their masters, exactly as before.
combined=ezdxf.new('R2010');combined.units=4
for filename,dx in [('modular.dxf',0),('modular_front.dxf',spec['width']+4)]:
 source=ezdxf.readfile(HOUSING/'modular'/filename);imp=Importer(source,combined);before=set(e.dxf.handle for e in combined.modelspace());imp.import_modelspace();imp.finalize()
 for e in combined.modelspace():
  if e.dxf.handle not in before:e.translate(dx,0,0)
combined.saveas(HOUSING/'modular/modular_2parts.dxf')
# Root native sketches retain real SketchText. Avoid duplicating their glyph outlines.
native=json.loads((VIEW/'source/modular-fusion-lettering.json').read_text())
text_boxes=[]
for t in native['texts']:
 pts=[p for path in t['paths'] for p in path];text_boxes.append([min(p[0] for p in pts)-.01,min(p[1] for p in pts)-.01,max(p[0] for p in pts)+.01,max(p[1] for p in pts)+.01])
doc=ezdxf.readfile(HOUSING/'modular/modular.dxf')
for e in list(doc.modelspace()):
 if e.dxf.layer!='GRAVUR':continue
 pts=list(make_path(e).flattening(.001))
 if any(all(a<=p.x<=c and b<=p.y<=d for p in pts) for a,b,c,d in text_boxes):doc.modelspace().delete_entity(e)
doc.saveas(HERE/'master-without-text-outlines.dxf')
# Exact cut-region topology and expected volume for the native BRep checks.
checks={}
for name in ['modular','modular_front']:
 d=ezdxf.readfile(HOUSING/'modular'/f'{name}.dxf')
 lines=[LineString([(p.x,p.y) for p in make_path(e).flattening(.0001)]) for e in d.modelspace() if e.dxf.layer=='SCHNITT']
 shape=max(polygonize(unary_union(lines)),key=lambda p:p.area)
 checks[name]={'area_mm2':shape.area,'holes':len(shape.interiors)}
assert checks['modular']['holes']==(27 if spec['matrix_cable_slot_merges_clamp'] else 28) and checks['modular_front']['holes']==4
runpy.run_path(str(VIEW/'build-modular.py'),run_name='__main__')
input_data={'spec':spec,'checks':checks,'nativeText':native,'baseEngraving':json.loads((VIEW/'assets/housing-modular.json').read_text())['base']['engravingFills'],'pcb_source_sha256':hashlib.sha256((REPO/'hardware/PCB/toern_revJ/toern_revJ.kicad_pcb').read_bytes()).hexdigest(),'step_path':'/tmp/toern-modular-current-revj.step'}
(HERE/'input.json').write_text(json.dumps(input_data,indent=2)+'\n')
archive=HOUSING/'modular/modular_laser_files.zip'
with zipfile.ZipFile(archive) as old:existing={n:old.read(n) for n in old.namelist()}
for name in ['modular.dxf','modular_front.dxf','modular_2parts.dxf']:
 existing[name]=(HOUSING/'modular'/name).read_bytes()
existing['reference/modular_clearances.dxf']=(HOUSING/'modular/modular_clearances.dxf').read_bytes()
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as out:
 for name,data in existing.items():out.writestr(name,data)
print('Prepared current panel/cover cutouts, six native text labels, filled engraving and centred/top-aligned frontplate branding.')
