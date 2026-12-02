"""Place the traced nautical vectors around encoder openings in assembled top view."""
import json,math,sys,importlib.util
from pathlib import Path
import numpy as np
from shapely.geometry import Polygon
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import prepare as prep
from curve_keys import curve_key

def full_curve(c):
 c=dict(c,fixed=True,construction=False)
 if c['type']=='Arc3D':
  a,m,e=map(np.array,(c['start'],c['mid'],c['end']))
  ctr=np.linalg.solve(2*np.array([m-a,e-a]),np.array([m@m-a@a,e@e-a@a]));v=m-a;w=e-a
  c.update(center=ctr.tolist(),radius=float(np.linalg.norm(a-ctr)),normal=[0,0,float(np.sign(v[0]*w[1]-v[1]*w[0]))])
 if c['type']=='Circle3D':c['normal']=[0,0,1]
 for k in ('start','end','center','mid'):
  if k in c:c[k]=c[k][:2]+[0]
 return c

def main():
 p=HERE/'layout-reference.json';layout=json.loads(p.read_text());sk=next(s for s in layout['sketches'] if s['name']=='COMMON')
 spec=json.load(open(HERE/'top-icons.json'))
 if sk.get('icons'):
  names={i['name'] for i in spec['icons']}
  replaced={j for icon in sk['icons'] if icon['name'] in names for j in icon['curve_indices']}
  kept=[j for j in range(len(sk['curves'])) if j not in replaced];remap={j:k for k,j in enumerate(kept)}
  sk['curves']=[sk['curves'][j] for j in kept]
  sk['icons']=[dict(icon,curve_indices=[remap[j] for j in icon['curve_indices']]) for icon in sk['icons'] if icon['name'] not in names]
 holes=sorted([i for i in prep.ENVELOPES if i['sketch']=='COMMON' and i.get('opening_radius')==5.5],key=lambda i:-i['center'][1])
 assert len(holes)==4
 history=json.load(open(HERE/'artwork-history-keys.json'));report=[]
 for index,(icon,hole,angle) in enumerate(zip(spec['icons'],holes,spec['angles_deg']),1):
  ax,ay=hole['center'];a=math.radians(angle);r=spec['knob_distance_mm'];target=[ax+r*math.sin(a),ay-r*math.cos(a)]
  def position(p):x,y=p;return [target[0]+y,target[1]-x]
  curves=[]
  for rec in icon['regions']:
   poly=Polygon([position(p) for p in rec['outer']],[[position(p) for p in ring] for ring in rec['holes']])
   tolerance=.006 if icon['name'] in ('compass','wind') else .012
   poly=poly.simplify(tolerance,preserve_topology=True)
   for ring in [poly.exterior,*poly.interiors]:curves += [full_curve(c) for c in prep.fit_ring(ring)]
  first=len(sk['curves']);sk['curves']+=curves
  record={'name':icon['name'],'encoder':index,'curve_indices':list(range(first,len(sk['curves']))),'center':target,'circle_radius':spec['circle_radius_mm'],'anchor':hole['center'],'angle_deg':angle,'radial_distance':r,'size_mm':spec['size_mm']}
  sk.setdefault('icons',[]).append(record);history['COMMON'] += [repr(curve_key(c)) for c in curves];report.append(dict(record,curve_count=len(curves)))
  print(icon['name'],'ENC',index,'angle',angle,'center',target,'curves',len(curves))
 layout['layout_revision']='compass_rudder_anchor_revision_20261201';layout['purpose']='Nautical panel engraving with corrected compass/wind references and orbital positions.'
 p.write_text(json.dumps(layout,indent=2)+'\n');(HERE/'artwork-history-keys.json').write_text(json.dumps({k:sorted(set(v)) for k,v in history.items()},indent=2)+'\n');(HERE/'top-icon-placement-validation.json').write_text(json.dumps({'size_mm':spec['size_mm'],'circle_radius_mm':spec['circle_radius_mm'],'knob_distance_mm':r,'icons':report},indent=2)+'\n')
if __name__=='__main__':main()
