"""Prepare smooth merged strokes clipped around stationary artwork and panel edges."""
import json,math,sys,importlib.util,collections
from pathlib import Path
import numpy as np
import cv2
from shapely.geometry import Polygon,Point,LineString,box
from shapely.ops import polygonize,unary_union
HERE=Path(__file__).resolve().parent;OUT=HERE.parent
sys.path.insert(0,str(OUT))
import nest_plate as n
from curve_keys import curve_key
module=importlib.util.spec_from_file_location('housing_build',HERE.parents[3]/'tools/board-explorer/build-housing.py')
build=importlib.util.module_from_spec(module);module.loader.exec_module(build)
REFERENCE=json.load(open(HERE/'layout-reference.json'))
CURRENT=json.load(open(OUT/'fusion_geometry.json'))
ENVELOPES=json.load(open(HERE/'opening-envelopes.json'))['outlines']
GAP=.9;STROKE=.2;CLEARANCE=.51;FIT=.003

def old_ring(c):
 return c['type']=='Circle3D' and math.dist(c['center'][:2],(207.2429147474,-241.87475757364))<.001 and any(abs(c['radius']-r)<.001 for r in (2.15,2.45))
def polygons(g):return [] if g.is_empty else ([g] if g.geom_type=='Polygon' else list(g.geoms))
def circle_fit(ps):
 a,b,c=np.array(ps[0]),np.array(ps[len(ps)//2]),np.array(ps[-1])
 mat=2*np.array([b-a,c-a]);rhs=np.array([b@b-a@a,c@c-a@a])
 if abs(np.linalg.det(mat))<1e-10:return None
 center=np.linalg.solve(mat,rhs);r=np.linalg.norm(a-center)
 if r<.06 or r>1000:return None
 if max(abs(np.linalg.norm(np.array(p)-center)-r) for p in ps)>FIT:return None
 angles=np.unwrap([math.atan2(p[1]-center[1],p[0]-center[0]) for p in ps])
 dif=np.diff(angles)
 if (np.any(dif>1e-6) and np.any(dif< -1e-6)) or abs(angles[-1]-angles[0])>math.pi*1.95:return None
 # Vertex-only residuals miss bulges along sparsely sampled straight sections.
 source=LineString(ps)
 steps=max(8,min(300,int(abs(angles[-1]-angles[0])*r/.1)+1))
 if any(source.distance(Point(*(center+r*np.array([math.cos(a),math.sin(a)]))))>FIT for a in np.linspace(angles[0],angles[-1],steps)):return None
 return {'type':'Arc3D','start':ps[0],'mid':ps[len(ps)//2],'end':ps[-1]}
def fit_open(ps):
 if len(ps)<2:return []
 a=np.array(ps[0]);b=np.array(ps[-1]);v=b-a;length=np.linalg.norm(v)
 if length>1e-9 and max(abs(v[0]*(p[1]-a[1])-v[1]*(p[0]-a[0]))/length for p in ps)<=FIT:
  return [{'type':'Line3D','start':ps[0],'end':ps[-1]}]
 if len(ps)>=3:
  arc=circle_fit(ps)
  if arc:return [arc]
 if len(ps)==2:return [{'type':'Line3D','start':ps[0],'end':ps[-1]}]
 mid=len(ps)//2
 return fit_open(ps[:mid+1])+fit_open(ps[mid:])
def fit_ring(ring):
 ps=[list(p) for p in ring.simplify(.0015,preserve_topology=True).coords]
 # Recognize complete circles independently of arbitrary contour start vertices.
 arr=np.array(ps[:-1]);mid=arr.mean(0)
 A=np.c_[2*arr[:,0],2*arr[:,1],np.ones(len(arr))];rhs=(arr*arr).sum(1)
 cx,cy,k=np.linalg.lstsq(A,rhs,rcond=None)[0];r=math.sqrt(max(0,k+cx*cx+cy*cy))
 # Rectangle corners are also cocircular. Check edge midpoints as well so
 # straight bars and square marks retain their reference silhouettes.
 checks=np.vstack([arr,(arr+np.roll(arr,-1,axis=0))/2])
 if max(abs(np.linalg.norm(p-[cx,cy])-r) for p in checks)<=FIT:
  return [{'type':'Circle3D','center':[float(cx),float(cy)],'radius':r}]
 mid=len(ps)//2
 return fit_open(ps[:mid+1])+fit_open(ps[mid:])

def prepare():
 result={'gap_mm':GAP,'stroke_mm':STROKE,'artwork_clearance_mm':.5,'panel_clearance_mm':.5,'sketches':[]}
 for sk in CURRENT['sketches']:
  ref=next(s for s in REFERENCE['sketches'] if s['name']==sk['name'])
  fixed=[c for c in ref['curves'] if not old_ring(c)]
  fixed_indices={old:new for new,old in enumerate(i for i,c in enumerate(ref['curves']) if not old_ring(c))}
  icon_metadata=[dict(icon,curve_indices=[fixed_indices[i] for i in icon['curve_indices']]) for icon in ref.get('icons',[])]
  cuts=[c for c in sk['curves'] if not c['fixed'] and not c['construction']]
  pieces=list(polygonize(unary_union([n.line(c) for c in cuts])))
  shells=[Polygon(p.exterior) for p in pieces]
  panels=[p for p in shells if not any(q.area>p.area+.01 and q.buffer(.0001).covers(p) for q in shells)]
  material=unary_union([p for p in pieces if any(p.exterior.equals(q.exterior) for q in panels)])
  artwork=build.engraving_regions([n.points(c) for c in fixed]+[n.points(c) for t in ref['texts'] for c in t['curves']])
  # Icon geometry and envelope centres are explicit, independent of symbol direction.
  blockers=[artwork];icon_bodies=[]
  for icon in ref.get('icons',[]):
   paths=[n.line(ref['curves'][i]) for i in icon['curve_indices']]
   if 'touch' in icon:
    glyph=build.engraving_regions([n.points(ref['curves'][i]) for i in icon['curve_indices']],tolerance=.000001)
    panel=next(p for p in panels if p.covers(Point(*icon['anchor'])))
    assert panel.buffer(-.499).covers(glyph), 'Touch glyph crosses a panel edge or finger joint: '+icon['name']
    assert glyph.distance(unary_union([n.line(c) for c in cuts]))>=.499, 'Touch glyph too close to a cutout: '+icon['name']
   blockers.append(unary_union(paths).convex_hull)
   icon_bodies.append(Point(*icon['center']).buffer(icon['circle_radius'],quad_segs=96))
  text_bodies=[];sd_bodies=[];onoff_bodies=[]
  for t in ref['texts']:
   paths=[n.line(c) for c in t['curves']];blockers.append(unary_union(paths).convex_hull)
   if sk['name']=='COMMON':continue # top logo is artwork, not an outlined label
   pts=np.array([p for path in paths for p in path.coords],dtype=np.float32)
   (cx,cy),radius=cv2.minEnclosingCircle(pts)
   body=Point(cx,cy).buffer(float(radius),quad_segs=96)
   if t['text']=='SD':sd_bodies.append(body)
   elif t['text']=='ON/OFF':onoff_bodies.append(body)
   else:text_bodies.append(body)
  artwork=unary_union(blockers)
  bodies=[];opening_count=0
  for item in ENVELOPES:
   if item['sketch']!=sk['name']:continue
   is_sd=False;is_switch=False
   if item['kind']=='circle':body=Point(*item['center']).buffer(item['envelope_radius'],quad_segs=96)
   else:
    if sk['name']=='COMMON':continue # no grille outlines
    x0,y0,x1,y1=item['bounds'];r=item['corner_radius']
    body=box(x0+r,y0+r,x1-r,y1-r).buffer(r,quad_segs=48)
    is_sd=80<x0<90 and y0< -140
    is_switch=abs((x0+x1)/2-275.28918519167)<.01 and -120<y0<-110
   opening_count+=1
   if is_sd:sd_bodies.append(body)
   elif is_switch:onoff_bodies.append(body)
   else:bodies.append(body)
  bodies+=icon_bodies+text_bodies
  def merge(group):
   if not group:return Polygon()
   joined=unary_union([p.buffer(GAP+STROKE,quad_segs=64) for p in group])
   return unary_union([p.buffer(.8,quad_segs=48).buffer(-.8,quad_segs=48) for p in polygons(joined)])
  def stroke(blob):
   return blob.difference(blob.buffer(-STROKE,quad_segs=32)).intersection(material.buffer(-CLEARANCE)).difference(artwork.buffer(CLEARANCE,quad_segs=32)).buffer(0)
  blobs=merge(bodies);sd_blob=merge(sd_bodies);onoff_blob=merge(onoff_bodies)
  assert not onoff_bodies or len(polygons(onoff_blob))==1,'ON/OFF circle must merge with switch outline'
  sd_strokes=stroke(sd_blob) if sd_bodies else Polygon()
  onoff_strokes=stroke(onoff_blob) if onoff_bodies else Polygon()
  main_strokes=stroke(blobs)
  # The SD group has priority. The jack/SUN border stops before its outline,
  # and never reappears inside the SD envelope.
  if sd_bodies:main_strokes=main_strokes.difference(sd_blob.buffer(CLEARANCE,quad_segs=48)).buffer(0)
  if onoff_bodies:main_strokes=main_strokes.difference(onoff_blob.buffer(CLEARANCE,quad_segs=48)).buffer(0)
  assert not onoff_bodies or main_strokes.distance(onoff_strokes)>=CLEARANCE-.0001
  assert not sd_bodies or main_strokes.distance(sd_strokes)>=CLEARANCE-.0001
  strokes=unary_union([main_strokes,sd_strokes,onoff_strokes])
  assert strokes.distance(artwork)>=CLEARANCE-.0001
  # Retain exact Fusion entities for geometrically unchanged stroke regions.
  wanted=collections.Counter(curve_key(c) for c in fixed);prior=[]
  history_file=HERE/'artwork-history-keys.json'
  history=set(json.load(open(history_file)).get(sk['name'],[])) if history_file.exists() else set()
  for c in sk['curves']:
   if not c['fixed'] or c['construction']:continue
   k=curve_key(c)
   if wanted[k]:wanted[k]-=1
   elif repr(k) not in history:prior.append(c)
  old_regions=build.engraving_regions([n.points(c) for c in prior],tolerance=.000001)
  old_polys=polygons(old_regions);old_lines=[n.line(c) for c in prior]
  curves=[];reused=0
  for p in polygons(strokes):
   if p.area<.0005:continue
   match=next((q for q in old_polys if abs(p.area-q.area)<max(.1,p.area*.02) and p.boundary.hausdorff_distance(q.boundary)<.008),None)
   candidates=[]
   if match is not None:
    boundary=match.boundary.buffer(.015)
    candidates=[c for c,ls in zip(prior,old_lines) if boundary.covers(ls)]
   if candidates:curves+=candidates;reused+=len(candidates)
   else:
    for ring in [p.exterior]+list(p.interiors):curves+=fit_ring(ring)
  result['sketches'].append({'name':sk['name'],'fixed_reference':fixed,'text_reference':ref['texts'],'outline_curves':curves,'opening_count':opening_count,'icon_count':len(icon_bodies),'icons_metadata':icon_metadata,'reused_curves':reused,'text_count':len(ref['texts']),'merged_contours':len(polygons(blobs))+len(polygons(sd_blob))+len(polygons(onoff_blob)),'onoff_regions':build.polygon_records(onoff_strokes),'onoff_envelope':build.polygon_records(onoff_blob),'sd_regions':build.polygon_records(sd_strokes),'main_regions':build.polygon_records(main_strokes),'regions':build.polygon_records(strokes)})
  print(sk['name'],opening_count,'openings +',len(icon_bodies),'icons +',len(ref['texts']),'texts ->',len(polygons(blobs))+len(polygons(sd_blob))+len(polygons(onoff_blob)),'merged contours;',len(curves),'CAD curves')
 (HERE/'outlines.json').write_text(json.dumps(result,indent=2)+'\n')
 return result
if __name__=='__main__':prepare()
