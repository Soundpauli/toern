"""Build an offline preview from the live Fusion snapshot; requires shapely."""
from pathlib import Path
import base64, json, hashlib
from itertools import combinations
from shapely.geometry import LineString, Polygon, box
from shapely.affinity import translate
from shapely.ops import polygonize_full, unary_union
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
r=json.loads((HERE/'source.json').read_text())
lines=[LineString([tuple(round(v,4) for v in c[k][:2]) for k in ('start','end')]) for c in r['curves'] if not c['construction']]
polys,dangles,cuts,invalid=polygonize_full(lines)
assert len(polys.geoms)==4 and not any(g.length for g in (dangles,cuts,invalid))
parts=[]
for i,p in enumerate(polys.geoms):
 x,y,xx,yy=p.bounds
 pts=[[round(a-x,4),round(b-y,4)] for a,b in list(p.exterior.coords)[:-1]]
 if i==3: pts=[[round(33.2-a,4),round(33-b,4)] for a,b in pts]
 parts.append({'name':['A · Wand mit Aussparung','B · Wand mit Zapfen','C · Dreieck unten','D · Dreieck oben'][i], 'points':pts,'source_origin':[x,y], 'bounds_mm':[round(xx-x,4),round(yy-y,4)]})

def strips(poly,z):
 section=poly.intersection(LineString([(-100,z),(100,z)]))
 if section.is_empty:return []
 return [section] if section.geom_type=='LineString' else [g for g in section.geoms if g.geom_type=='LineString']
def section(i,z,t,align=False):
 p=Polygon(parts[i]['points'])
 if i==2 and align:p=translate(p,yoff=-.2)
 if i==0:return unary_union([box(30,g.bounds[0],30+t,g.bounds[2]) for g in strips(p,z)])
 if i==1:return unary_union([box(g.bounds[0],0,g.bounds[2],t) for g in strips(p,z)])
 return p if ((i==2 and 0<z<t) or (i==3 and 60-t<z<60)) else Polygon()
def collisions(t,align=False):
 zs=sorted(set([0,60,t,60-t]+[p[1] for part in parts[:2] for p in part['points']]))
 result=[]
 for i,j in combinations(range(4),2):
  slabs=[];volume=0
  for z0,z1 in zip(zs,zs[1:]):
   q=section(i,(z0+z1)/2,t,align).intersection(section(j,(z0+z1)/2,t,align))
   if q.area<1e-8:continue
   volume+=q.area*(z1-z0)
   for g in ([q] if q.geom_type=='Polygon' else q.geoms):
    if g.area>1e-8:slabs.append({'points':list(g.exterior.coords),'z':z0,'depth':z1-z0})
  if volume>1e-7:result.append({'pair':[i,j],'volume_mm3':round(volume,6),'slabs':slabs})
 return result
report={'source_sha256':hashlib.sha256((HERE/'source.json').read_bytes()).hexdigest(),'curves':len(lines),'closed_profiles':4,'fully_constrained':r['is_fully_constrained'],'parts':parts,'collisions':{str(t):collisions(t) for t in (3.0,3.2)}}
report['aligned_collisions']={str(t):collisions(t,True) for t in (3.0,3.2)}
(HERE/'analysis.json').write_text(json.dumps(report,indent=2)+'\n')
vendor=ROOT/'tools/board-explorer/vendor/three'
def data(s):return 'data:text/javascript;base64,'+base64.b64encode(s.encode()).decode()
imports={'three-core':data((vendor/'three.core.js').read_text()),'three':data((vendor/'three.module.js').read_text().replace("'./three.core.js'","'three-core'")),'orbit':data((vendor/'examples/jsm/controls/OrbitControls.js').read_text())}
html=(HERE/'viewer.template.html').read_text().replace('__IMPORTMAP__',json.dumps({'imports':imports})).replace('__MODEL__',json.dumps(report)).replace('__LICENSE__',(vendor/'LICENSE').read_text())
(HERE/'teststueck.html').write_text(html)
print(json.dumps({k:v for k,v in report.items() if k not in ('parts','collisions','aligned_collisions')},indent=2))
for t,cs in report['collisions'].items():print(t,[(c['pair'],c['volume_mm3']) for c in cs])
