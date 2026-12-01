import json,sys,math,importlib.util,numpy as np
from shapely.geometry import Polygon
from shapely.ops import unary_union
sys.path.insert(0,'hardware/housing/exports');import nest_plate as n
mod=importlib.util.spec_from_file_location('build','tools/board-explorer/build-housing.py');b=importlib.util.module_from_spec(mod);mod.loader.exec_module(b)
for s in json.load(open('hardware/housing/exports/HoleOutlines/outlines.json'))['sketches']:
 paths=[]
 for c in s['outline_curves']:
  if c['type']=='Arc3D':
   a,m,e=map(np.array,(c['start'][:2],c['mid'][:2],c['end'][:2]));center=np.linalg.solve(2*np.array([m-a,e-a]),np.array([m@m-a@a,e@e-a@a]));v=m-a;w=e-a
   c=dict(c,center=center.tolist(),radius=float(np.linalg.norm(a-center)),normal=[0,0,float(np.sign(v[0]*w[1]-v[1]*w[0]))])
  paths.append(n.points(c))
 actual=b.engraving_regions(paths,tolerance=.000001)
 expected=unary_union([Polygon(p['outer'],p['holes']) for p in s['regions']])
 delta=actual.symmetric_difference(expected).area
 print(s['name'],'prepared stroke area',round(actual.area,3),'intended',round(expected.area,3),'deviation',round(delta,4))
 assert delta<max(.6,expected.area*.015)
