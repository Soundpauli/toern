"""Prepare the alternative housing artwork in the assembled outside-view frames."""
from pathlib import Path
import json,sys,math,importlib.util,copy
import numpy as np
from shapely.geometry import Polygon,Point,LineString,box
from shapely.ops import unary_union
from shapely import affinity
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties
HERE=Path(__file__).resolve().parent;OUT=HERE.parent;LEGACY=OUT/'HoleOutlines'
sys.path.insert(0,str(LEGACY))
# Import under a distinct module name when running this file as a script.
sp=importlib.util.spec_from_file_location('contour_prepare',LEGACY/'prepare.py');prep=importlib.util.module_from_spec(sp);sp.loader.exec_module(prep)
sp=importlib.util.spec_from_file_location('top_icons',LEGACY/'add-top-icons.py');top=importlib.util.module_from_spec(sp);sp.loader.exec_module(top)
from curve_keys import curve_key
FONT=Path('/Users/jank/Library/Fonts')

def text_shape(text,font,height):
 path=TextPath((0,0),text,size=1,prop=FontProperties(fname=str(FONT/font)))
 shape=Polygon()
 for ring in path.to_polygons():
  poly=Polygon(ring).buffer(0)
  if not poly.is_empty:shape=shape.symmetric_difference(poly)
 x0,y0,x1,y1=shape.bounds;shape=affinity.translate(shape,-(x0+x1)/2,-(y0+y1)/2)
 shape=affinity.scale(shape,height/(y1-y0),height/(y1-y0),origin=(0,0))
 r=max(math.hypot(x,y) for p in prep.polygons(shape) for x,y in p.exterior.coords)
 if r>1.613056:shape=affinity.scale(shape,1.613056/r,1.613056/r,origin=(0,0))
 return shape

def heart_shape():
 # Four cubic Bezier segments form a simple, filled, symmetric heart.
 segments=[[(0,-1.15),(-.18,-.97),(-1.45,-.03),(-1.22,.72)],
           [(-1.22,.72),(-1.02,1.35),(-.28,1.32),(0,.72)],
           [(0,.72),(.28,1.32),(1.02,1.35),(1.22,.72)],
           [(1.22,.72),(1.45,-.03),(.18,-.97),(0,-1.15)]]
 points=[]
 for segment in segments:
  a,b,c,d=map(np.array,segment)
  for t in np.linspace(0,1,65)[:-1]:points.append(((1-t)**3*a+3*(1-t)**2*t*b+3*(1-t)*t*t*c+t**3*d).tolist())
 shape=Polygon(points);assert shape.is_valid
 x0,y0,x1,y1=shape.bounds
 return affinity.translate(shape,-(x0+x1)/2,-(y0+y1)/2)

def full_curves(shape):
 result=[]
 for poly in prep.polygons(shape):
  for ring in [poly.exterior,*poly.interiors]:result += [top.full_curve(c) for c in prep.fit_ring(ring)]
 return result

def frame_shape(shape,frame,center):
 # Local x points outside-view right; local y points outside-view up.
 matrix={'top':[0,1,-1,0,center[0],center[1]],'bezel':[1,0,0,-1,center[0],center[1]],'rear':[1,0,0,1,center[0],center[1]],'right':[-1,0,0,-1,center[0],center[1]]}[frame]
 return affinity.affine_transform(shape,matrix)

def append_icon(sk,old,shape,actual_touch=None,name=None,angle=None):
 meta=copy.deepcopy(old)
 if actual_touch is not None:meta['touch']=actual_touch
 if angle is not None:
  a=math.radians(angle);r=old.get('radial_distance',8);ax,ay=old['anchor'];right=r*math.cos(a);up=r*math.sin(a)
  meta['center']=[ax+up,ay-right] if old['frame']=='top' else ([ax+right,ay-up] if old['frame']=='bezel' else [ax+right,ay+up])
  meta['angle_deg']=angle
 if name:meta['name']=name;meta['symbol']=name
 curves=full_curves(frame_shape(shape,meta.get('frame','right'),meta['center']))
 start=len(sk['curves']);sk['curves']+=curves;meta['curve_indices']=list(range(start,len(sk['curves'])))
 sk['icons'].append(meta)
 return meta

def main():
 layout=json.load(open(LEGACY/'layout-reference.json'));before=json.load(open(HERE.parents[1]/'32_16/maritime/source/fusion_geometry.json'))
 history=json.load(open(LEGACY/'artwork-history-keys.json'));text_moves=[];report=[]
 shapes={
  1:unary_union([LineString([(-1.15,y),(1.15,y)]).buffer(.14,cap_style='round') for y in [-.8,0,.8]]),
  4:heart_shape(),
  5:text_shape('fn','SpaceGrotesk-Regular.ttf',1.8),
  3:text_shape('REC','BebasNeue-Regular.ttf',1.8),
 }
 for sk in layout['sketches']:
  oldicons=copy.deepcopy(sk['icons']);oldcurves=sk['curves'];oldsource=next(s for s in before['sketches'] if s['name']==sk['name'])
  replaced=[i for i in oldicons if 'encoder' in i or 'touch' in i or i['name']=='hourglass']
  remove={j for i in replaced for j in i['curve_indices']}
  # Retain the native front branding's current position, including its existing 1 mm shift.
  def front(c):
   ps=prep.n.points(c)
   return all(175<x<336 and -99<y<-84 for x,y in ps)
  if sk['name']=='COMMON':remove|={j for j,c in enumerate(oldcurves) if front(c)}
  kept=[j for j in range(len(oldcurves)) if j not in remove];remap={j:k for k,j in enumerate(kept)}
  sk['curves']=[oldcurves[j] for j in kept]
  sk['icons']=[dict(i,curve_indices=[remap[j] for j in i['curve_indices']]) for i in oldicons if i not in replaced]
  # Keep the actual current native labels and avoid stale historical reference curves.
  sk['texts']=copy.deepcopy(oldsource['texts'])
  if sk['name']=='COMMON':
   sk['curves'] += [copy.deepcopy(c) for c in oldsource['curves'] if c['fixed'] and not c['construction'] and front(c)]
   # Historical source touch IDs map to the explorer's outside-view control IDs.
   mapping={5:(1,180),4:(2,0),1:(4,180),2:(5,0)}
   for source_touch,(actual,angle) in mapping.items():
    icon=next(i for i in oldicons if i.get('touch')==source_touch)
    if actual==2:
     region=prep.build.engraving_regions([prep.n.points(oldcurves[j]) for j in icon['curve_indices']],tolerance=.000001)
     # Invert the bezel frame into local upright coordinates.
     shape=affinity.affine_transform(region,[1,0,0,-1,-icon['center'][0],icon['center'][1]])
    else:shape=shapes[actual]
    name={1:'touch1-menu',2:'touch2-eye',4:'touch4-heart',5:'touch5-fn'}[actual]
    meta=append_icon(sk,icon,shape,actual,name,angle);report.append(dict(sketch=sk['name'],**meta))
  else:
   icon=next(i for i in oldicons if i.get('touch')==3)
   report.append(dict(sketch=sk['name'],**append_icon(sk,icon,shapes[3],3,'touch3-REC')))
   clock=next(i for i in oldicons if i['name']=='hourglass')
   shape=Point(0,0).buffer(1.28,quad_segs=96).difference(Point(0,0).buffer(1.08,quad_segs=96))
   shape=unary_union([shape,LineString([(0,.72),(0,0),(.52,0)]).buffer(.1,cap_style='round',join_style='round')])
   meta=append_icon(sk,clock,shape,name='clock');report.append(dict(sketch=sk['name'],**meta))
   tx=next(t for t in sk['texts'] if t['text']=='ON/OFF');ps=[p for c in tx['curves'] for p in prep.n.points(c)]
   cx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;cy=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
   anchor=layout['label_targets']['ON/OFF']['anchor'];target=[anchor[0],anchor[1]+4.0];dx,dy=target[0]-cx,target[1]-cy
   for c in tx['curves']:
    for key in ('start','end','center','mid'):
     if key in c:c[key][0]+=dx;c[key][1]+=dy
    if 'points' in c:
     for p in c['points']:p[0]+=dx;p[1]+=dy
   layout['label_targets']['ON/OFF'].update(center=target,hour=6,radial_distance=4.0)
   text_moves.append({'sketch':sk['name'],'text':'ON/OFF','translation_mm':[dx,dy],'center_mm':target})
  history[sk['name']]+= [repr(curve_key(c)) for c in oldsource['curves'] if c['fixed'] and not c['construction']]
 layout['layout_revision']='alternative_heart_touch4_left_touch5_right_20261207';layout['purpose']='Alternative functional control artwork, without encoder decoration; touch symbols retain circles.'
 (HERE/'layout-reference.json').write_text(json.dumps(layout,indent=2)+'\n')
 (HERE/'artwork-history-keys.json').write_text(json.dumps(history,indent=2)+'\n')
 envelopes=[e for e in prep.ENVELOPES if not(e['sketch']=='COMMON' and e.get('opening_radius')==5.5)]
 prep.HERE=HERE;prep.REFERENCE=layout;prep.CURRENT=before;prep.ENVELOPES=envelopes
 result=prep.prepare()
 (HERE/'placement.json').write_text(json.dumps({'text_moves':text_moves,'icons':report,'encoder_artwork':False,'touch_circles':True},indent=2)+'\n')
 print('Prepared alternative artwork, native text moves:',text_moves)
if __name__=='__main__':main()
