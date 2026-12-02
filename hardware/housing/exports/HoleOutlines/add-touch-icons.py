"""Install SUN-sized touch-button glyphs in each assembled panel's upright frame."""
import json,math,sys
from pathlib import Path
from shapely.geometry import Polygon
HERE=Path(__file__).resolve().parent;sys.path.insert(0,str(HERE))
import prepare as prep
from curve_keys import curve_key
import importlib.util
mod=importlib.util.spec_from_file_location('top_icons',HERE/'add-top-icons.py');top=importlib.util.module_from_spec(mod);mod.loader.exec_module(top)

def main():
 p=HERE/'layout-reference.json';layout=json.loads(p.read_text());spec=json.load(open(HERE/'touch-icons.json'));history=json.load(open(HERE/'artwork-history-keys.json'));report=[]
 for sk in layout['sketches']:
  old=[i for i in sk.get('icons',[]) if 'touch' in i];removed={j for i in old for j in i['curve_indices']}
  kept=[j for j in range(len(sk['curves'])) if j not in removed];remap={j:k for k,j in enumerate(kept)}
  sk['curves']=[sk['curves'][j] for j in kept];sk['icons']=[dict(i,curve_indices=[remap[j] for j in i['curve_indices']]) for i in sk.get('icons',[]) if 'touch' not in i]
  if sk['name']=='COMMON':
   placements=[(1,'top','COMMON_1',[236.0404211152202,-204.7747575737867]),(2,'top','COMMON_1',[236.0404211146983,-278.97475757378663]),(4,'bezel','COMMON_2',[185.84595843385148,-144.6985403268445]),(5,'bezel','COMMON_2',[321.160021878748,-144.698540326882])]
  else:placements=[(3,'rear',sk['name']+'_3',[156.94410562570337,-139.4933926716287])]
  for touch,frame,plate,anchor in placements:
   icon=next(i for i in spec['icons'] if i['touch']==touch);placement=spec.get('placement_overrides',{}).get(str(touch),{});angle=placement.get('angle_deg',spec['angle_deg']);a=math.radians(angle);r=placement.get('radial_distance_mm',spec['radial_distance_mm']);right=r*math.cos(a);up=r*math.sin(a);ax,ay=anchor
   target=[ax+up,ay-right] if frame=='top' else ([ax+right,ay-up] if frame=='bezel' else [ax+right,ay+up])
   def position(p):
    x,y=p
    return [target[0]+y,target[1]-x] if frame=='top' else ([target[0]+x,target[1]-y] if frame=='bezel' else [target[0]+x,target[1]+y])
   curves=[]
   for rec in icon['regions']:
    poly=Polygon([position(p) for p in rec['outer']],[[position(p) for p in ring] for ring in rec['holes']]).simplify(.004,preserve_topology=True)
    for ring in [poly.exterior,*poly.interiors]:curves += [top.full_curve(c) for c in prep.fit_ring(ring)]
   first=len(sk['curves']);sk['curves']+=curves
   record={'name':f'touch{touch}-{icon["name"]}','touch':touch,'symbol':icon['name'],'frame':frame,'plate':plate,'curve_indices':list(range(first,len(sk['curves']))),'center':target,'anchor':anchor,'circle_radius':spec['circle_radius_mm'],'radial_distance':r,'angle_deg':angle}
   sk['icons'].append(record);history[sk['name']]+=[repr(curve_key(c)) for c in curves];report.append(dict(sketch=sk['name'],**record,curve_count=len(curves)));print(sk['name'],touch,icon['name'],frame,'center',target,'curves',len(curves))
 layout['layout_revision']='touch_icons_20261201';layout['purpose']='Approved housing engravings with five SUN-sized touch glyphs in assembled panel frames.'
 p.write_text(json.dumps(layout,indent=2)+'\n');(HERE/'artwork-history-keys.json').write_text(json.dumps({k:sorted(set(v)) for k,v in history.items()},indent=2)+'\n');(HERE/'touch-icon-placement-validation.json').write_text(json.dumps({'angle_deg':spec['angle_deg'],'radial_distance_mm':spec['radial_distance_mm'],'placement_overrides':spec.get('placement_overrides',{}),'circle_radius_mm':spec['circle_radius_mm'],'icons':report},indent=2)+'\n')
if __name__=='__main__':main()
