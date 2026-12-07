"""Check preserved viewer connector meshes against the new panel apertures.
Uses existing GLB privately; writes measurements only, never redistributes connector models.
"""
from pathlib import Path
import struct,json,numpy as np
from shapely.geometry import Polygon
from shapely.ops import unary_union
H=Path(__file__).resolve().parent;ROOT=H.parents[2];D=H/'draft'
f=(ROOT/'tools/board-explorer/assets/revj.glb').read_bytes();n=struct.unpack_from('<I',f,12)[0];j=json.loads(f[20:20+n]);off=20+n;ln=struct.unpack_from('<I',f,off)[0];buf=f[off+8:off+8+ln]
def accessor(idx):
 a=j['accessors'][idx];b=j['bufferViews'][a['bufferView']];dt={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']];dim={'SCALAR':1,'VEC3':3,'VEC2':2,'VEC4':4}[a['type']]
 stride=b.get('byteStride',np.dtype(dt).itemsize*dim)
 return np.ndarray((a['count'],dim),dtype=dt,buffer=buf,offset=b.get('byteOffset',0)+a.get('byteOffset',0),strides=(stride,np.dtype(dt).itemsize)).copy()
def transform(n):
 if 'matrix'in n:return np.array(n['matrix']).reshape(4,4).T
 m=np.eye(4);x,y,z,w=n.get('rotation',[0,0,0,1]);m[:3,:3]=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])@np.diag(n.get('scale',[1,1,1]));m[:3,3]=n.get('translation',[0,0,0]);return m
wanted={'J1':(0,28,29.5,'32_16_5'),'J5':(0,28,29.5,'32_16_5'),'J6':(1,98.06,99.56,'32_16_3'),'J7':(1,98.06,99.56,'32_16_3'),'J8':(1,98.06,99.56,'32_16_3'),'J4':(0,28,29.5,'32_16_5'),'J33':(0,28,29.5,'32_16_5')}
triangles={key:[] for key in wanted}
def walk(i,parent,ref=None):
 node=j['nodes'][i];m=parent@transform(node);ref=node.get('name') if node.get('name') in wanted else ref
 if ref and 'mesh'in node:
  for prim in j['meshes'][node['mesh']]['primitives']:
   assert prim.get('mode',4)==4
   vs=accessor(prim['attributes']['POSITION']);vs=(np.column_stack([vs,np.ones(len(vs))])@m.T)[:,:3]*1000;vs=vs[:,[0,2,1]]
   ids=accessor(prim['indices']).reshape(-1,3) if 'indices'in prim else np.arange(len(vs)).reshape(-1,3)
   triangles[ref].extend(vs[ids])
 for child in node.get('children',[]):walk(child,m,ref)
for i in j['scenes'][0]['nodes']:walk(i,np.eye(4))
def clip(poly,axis,val,sign):
 out=[]
 for k,a in enumerate(poly):
  b=poly[(k+1)%len(poly)];ia=sign*(a[axis]-val)>=-1e-10;ib=sign*(b[axis]-val)>=-1e-10
  if ia:out.append(a)
  if ia!=ib:out.append(a+(b-a)*((val-a[axis])/(b[axis]-a[axis])))
 return out
features=json.loads((D/'source-hole-register.json').read_text());report=[]
for ref,(axis,lo,hi,panel) in wanted.items():
 ij=[x for x in range(3) if x!=axis];shapes=[]
 for tri in triangles[ref]:
  if tri[:,axis].max()<lo or tri[:,axis].min()>hi:continue
  q=clip(list(tri),axis,lo,1)
  if q:q=clip(q,axis,hi,-1)
  if len(q)>=3:
   sh=Polygon([[pt[x] for x in ij] for pt in q]).buffer(0)
   if sh.area>1e-10:shapes.append(sh)
 needed=unary_union(shapes)
 avail=unary_union([Polygon([[pt[x] for x in ij] for pt in fe['points_internal_mm']]) for fe in features if fe.get('source_panel')==panel]).buffer(.01)
 clash=needed.difference(avail);bounds=needed.bounds
 allpts=np.array(triangles[ref]).reshape(-1,3)
 row={'ref':ref,'panel':panel,'triangle_count':len(triangles[ref]),'mesh_bounds_internal_mm':[allpts.min(axis=0).tolist(),allpts.max(axis=0).tolist()],'panel_crossing_projected_bounds_mm':list(bounds) if not needed.is_empty else None,'uncovered_projected_surface_mm2':clash.area,'pass':clash.area<.01 if not needed.is_empty else None,'status':'CHECKED_MESH_CROSSING' if not needed.is_empty else 'NO_MESH_CROSSES_PANEL; PLUG_ACCESS_NOT_VERIFIED','limitation':'Existing GLB tessellation, nominal geometry only; no plug-body or manufacturing tolerances'}
 report.append(row);print(ref,clash.area,list(bounds),flush=True)
(D/'explorer-connector-clearance.json').write_text(json.dumps(report,indent=2))
