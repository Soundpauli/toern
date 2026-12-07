"""Verify native cable-slit export against the session's pre-edit snapshot."""
from pathlib import Path
import json, importlib.util
from shapely.geometry import Polygon, box, Point
from shapely.ops import unary_union
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[3]
spec=importlib.util.spec_from_file_location('housing',ROOT/'tools/board-explorer/build-housing.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
source=m.SOURCE
m.SOURCE=HERE/'before.json';before=m.extract_parts()
m.SOURCE=source;after=m.extract_parts()
assert before.keys()==after.keys()
report={'width_mm':1.7,'depth_below_recess_mm':8,'bottom_radius_mm':.85,'centres_from_left_mm':[34.8,38.8,42.8],'variants':[]}
for name,old in before.items():
 p=Polygon(old['outer']);q=Polygon(after[name]['outer'])
 if name in ('16_16_3','32_16_3'):
  slots=unary_union([unary_union([box(x-.85,19.8+.85,x+.85,32),Point(x,19.8+.85).buffer(.85,quad_segs=64)]) for x in [34.8,38.8,42.8]])
  expected=p.difference(slots)
  assert q.symmetric_difference(expected).area<.08,(name,q.symmetric_difference(expected).area)
  assert old['holes']==after[name]['holes'],'Connector holes changed'
  assert old['engravings']==after[name]['engravings'],'Engraving changed'
  report['variants'].append({'part':name,'difference_from_expected_mm2':q.symmetric_difference(expected).area})
 else:
  assert old==after[name],name+' changed'
a=json.loads((HERE/'before.json').read_text());b=json.loads(source.read_text())
for s,t in zip(a['sketches'],b['sketches']):
 assert s['name']==t['name']
 assert s['texts']==t['texts']
 def normalized(v):
  if isinstance(v,float):return round(v,7)
  if isinstance(v,list):return [normalized(x) for x in v]
  if isinstance(v,dict):return {k:normalized(x) for k,x in v.items()}
  return v
 assert normalized([c for c in s['curves'] if c['fixed'] or c['construction']])==normalized([c for c in t['curves'] if c['fixed'] or c['construction']])
plan=json.loads((HERE/'plan.json').read_text())
for item in plan['sketches']:
 sk=next(z for z in b['sketches'] if z['name']==item['name'])
 for x in [34.8,38.8,42.8]:
  cx=item['bounds_mm'][0]+x;cy=item['bottom_y_mm']+.85
  arcs=[c for c in sk['curves'] if c['type']=='Arc3D' and not c['fixed'] and abs(c['radius']-.85)<.00001 and abs(c['center'][0]-cx)<.00001 and abs(c['center'][1]-cy)<.00001]
  assert len(arcs)==1,(item['name'],x,'rounded bottom missing')
  arc=arcs[0]
  assert abs(abs(arc['start'][0]-arc['end'][0])-1.7)<.00001
  assert abs(arc['mid'][1]-item['bottom_y_mm'])<.00001
report['other_parts_and_engraving_preserved']=True
(HERE/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
p=after['32_16_3'];fig,(ax,detail)=plt.subplots(2,1,figsize=(12,6),gridspec_kw={'height_ratios':[1.1,1]})
for axes in (ax,detail):
 x,y=zip(*(p['outer']+[p['outer'][0]]));axes.fill(x,y,color='#e4d8c6');axes.plot(x,y,color='#333',lw=.8)
 for h in p['holes']:
  x,y=zip(*(h+[h[0]]));axes.fill(x,y,color='white');axes.plot(x,y,color='#333',lw=.7)
 for ep in p['engravings']:
  x,y=zip(*ep);axes.plot(x,y,color='#278367',lw=.45)
 axes.set_aspect('equal');axes.set_xlabel('mm from outside-view left edge');axes.set_ylabel('mm');axes.grid(alpha=.15)
ax.set_xlim(-2,168);ax.set_ylim(-2,34);ax.set_title('SD-slot wall · both desktop sizes · three 1.7 mm cable slits · rounded bottoms')
detail.set_xlim(31,47.5);detail.set_ylim(18,33)
for x in [34.8,38.8,42.8]:
 detail.annotate(f'{x} mm',xy=(x,19.8),xytext=(x,18.6),ha='center',fontsize=9)
detail.axhline(27.8,color='#b34c37',lw=.8,ls='--');detail.text(47.2,28.05,'recessed edge',ha='right',fontsize=8)
detail.annotate('',xy=(46,27.8),xytext=(46,19.8),arrowprops={'arrowstyle':'<->','color':'#b34c37'});detail.text(46.2,23.8,'8 mm',rotation=90,va='center',fontsize=9)
fig.tight_layout();fig.savefig(HERE/'preview.png',dpi=180)
print(json.dumps(report))
