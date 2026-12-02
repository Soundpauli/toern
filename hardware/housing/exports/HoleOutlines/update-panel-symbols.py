"""Install the hourglass and filled SUN while preserving their panel envelopes."""
import json,sys,importlib.util
from pathlib import Path
from shapely.geometry import Polygon
HERE=Path(__file__).resolve().parent;sys.path.insert(0,str(HERE))
import prepare as prep
from curve_keys import curve_key
mod=importlib.util.spec_from_file_location('top_icons',HERE/'add-top-icons.py');top=importlib.util.module_from_spec(mod);mod.loader.exec_module(top)
def main():
 p=HERE/'layout-reference.json';layout=json.loads(p.read_text());spec=json.load(open(HERE/'panel-symbols.json'));history=json.load(open(HERE/'artwork-history-keys.json'))
 for sk in layout['sketches']:
  if sk['name']=='COMMON':continue
  icon=next(i for i in sk['icons'] if i['name'] in ('clock','hourglass'));sun=next(i for i in sk['icons'] if i['name']=='sun')
  circles=[j for j in sun['curve_indices'] if sk['curves'][j]['type']=='Circle3D'];inner=min(circles,key=lambda j:sk['curves'][j]['radius']) if len(circles)>1 else None
  removed=set(icon['curve_indices'])|({inner} if inner is not None else set());kept=[j for j in range(len(sk['curves'])) if j not in removed];remap={j:k for k,j in enumerate(kept)}
  sk['curves']=[sk['curves'][j] for j in kept]
  for i in sk['icons']:i['curve_indices']=[remap[j] for j in i['curve_indices'] if j in remap]
  cx,cy=icon['center'];curves=[]
  # Right panel's outside frame is rotated 180 degrees relative to the flat sketch.
  def position(p):return [cx-p[0],cy-p[1]]
  for rec in spec['hourglass']['regions']:
   poly=Polygon([position(p) for p in rec['outer']],[[position(p) for p in r] for r in rec['holes']]).simplify(.004,preserve_topology=True)
   for ring in [poly.exterior,*poly.interiors]:curves += [top.full_curve(c) for c in prep.fit_ring(ring)]
  first=len(sk['curves']);sk['curves']+=curves;icon.update(name='hourglass',curve_indices=list(range(first,len(sk['curves']))));sun['filled']=True
  history[sk['name']]+=[repr(curve_key(c)) for c in curves]
  print(sk['name'],'hourglass curves',len(curves),'SUN centre filled')
 p.write_text(json.dumps(layout,indent=2)+'\n');(HERE/'artwork-history-keys.json').write_text(json.dumps({k:sorted(set(v)) for k,v in history.items()},indent=2)+'\n')
if __name__=='__main__':main()
