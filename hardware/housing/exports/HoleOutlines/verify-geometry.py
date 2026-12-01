import json,sys,math,importlib.util,collections
from pathlib import Path
from shapely.geometry import Polygon
from shapely.ops import unary_union,polygonize
from shapely import affinity
sys.path.insert(0,'hardware/housing/exports');import nest_plate as n
sys.path.insert(0,'hardware/housing/exports/HoleOutlines');from curve_keys import curve_key as key
mod=importlib.util.spec_from_file_location('build','tools/board-explorer/build-housing.py');b=importlib.util.module_from_spec(mod);mod.loader.exec_module(b)
old=json.load(open(sys.argv[1] if len(sys.argv)>1 else '/tmp/panel_before_clock_up20_left20.json'))
current=json.load(open('hardware/housing/exports/fusion_geometry.json'));plans=json.load(open('hardware/housing/exports/HoleOutlines/outlines.json'))
def records(ps):return unary_union([Polygon(p['outer'],p['holes']) for p in ps])
def midpoint(t):
 ps=[p for c in t['curves'] for p in n.points(c)]
 return [(min(x for x,y in ps)+max(x for x,y in ps))/2,(min(y for x,y in ps)+max(y for x,y in ps))/2]
report=[]
for before,after in zip(old['sketches'],current['sketches']):
 plan=next(p for p in plans['sketches'] if p['name']==after['name'])
 cuts=lambda s:[c for c in s['curves'] if not c['fixed'] and not c['construction']]
 assert cuts(before)==cuts(after),'Cutouts changed'
 assert after['texts']==plan['text_reference'],'Label positions changed unexpectedly'
 for t in before['texts']:
  if t['text'] in ('ON/OFF','SD'):continue
  assert t==next(v for v in after['texts'] if v['text']==t['text'])
 if after['name']!='COMMON':
  layout=json.load(open('hardware/housing/exports/HoleOutlines/layout-reference.json'))
  for label,target in layout['label_targets'].items():
   a=next(t for t in before['texts'] if t['text']==label);z=next(t for t in after['texts'] if t['text']==label);ac=midpoint(a);zc=midpoint(z)
   assert math.dist(zc,target['center'])<1e-5
   anchor=target['anchor']
   old_angle=math.atan2(ac[1]-anchor[1],ac[0]-anchor[0]);new_angle=math.atan2(zc[1]-anchor[1],zc[0]-anchor[0])
   if math.dist(ac,zc)>1e-5:assert abs((math.degrees(new_angle-old_angle)%360)-({'SD':20,'ON/OFF':40}[label]))<.001
   lettering=b.engraving_regions([n.points(c) for c in z['curves']],tolerance=.000001)
   assert lettering.distance(unary_union([n.line(c) for c in cuts(after)]))>=.499,'Lettering too close to cutout'
   orig=unary_union([n.line(c) for c in a['curves']]);changed=unary_union([n.line(c) for c in z['curves']])
   assert affinity.translate(orig,zc[0]-ac[0],zc[1]-ac[1]).hausdorff_distance(changed)<.0001
  icons=plan['icons_metadata']
  chevrons=[i for i in icons if 'chevron' in i['name']]
  assert len(chevrons)==4 and len(set(i['circle_radius'] for i in chevrons))==1
  for icon in icons:
   paths=[n.line(plan['fixed_reference'][j]) for j in icon['curve_indices']]
   if 'chevron' in icon['name']:
    bounds=unary_union(paths).bounds
    assert math.dist(icon['center'],[(bounds[0]+bounds[2])/2,(bounds[1]+bounds[3])/2])<.001
   if 'hour' in icon:
    dx=icon['center'][0]-icon['anchor'][0];dy=icon['center'][1]-icon['anchor'][1]
    if icon['name']!='sun':dx=-dx;dy=-dy
    hour=(math.atan2(dx,dy)*6/math.pi)%12
    assert abs(hour-icon['hour'])<.001
  row=[i['center'][1] for i in icons if i['name'] in ('chain','clock-out-chevron','clock-in-chevron')]
  assert max(row)-min(row)<1e-8,'Clock and chain icons not horizontally aligned'
  trio=[i['circle_radius'] for i in icons if i['name'] in ('microphone','sun','audio-in')]
  assert len(set(trio))==1
 else:
  assert len(plan['outline_curves'])==18 and all(c['type']=='Circle3D' for c in plan['outline_curves'])
 wanted=collections.Counter(key(c) for c in plan['fixed_reference']);outline=[]
 for c in after['curves']:
  if not c['fixed'] or c['construction']:continue
  k=key(c)
  if wanted[k]:wanted[k]-=1
  else:outline.append(c)
 assert not any(wanted.values()),'Icon positions or shape changed'
 assert len(outline)==len(plan['outline_curves'])
 actual=b.engraving_regions([n.points(c) for c in outline],tolerance=.000001);expected=records(plan['regions'])
 assert actual.symmetric_difference(expected).area<max(.6,expected.area*.015),'Contour geometry changed'
 artwork=b.engraving_regions([n.points(c) for c in plan['fixed_reference']]+[n.points(c) for t in after['texts'] for c in t['curves']])
 assert actual.distance(artwork)>=.499,'Too close to artwork'
 pieces=list(polygonize(unary_union([n.line(c) for c in cuts(after)])));shells=[Polygon(p.exterior) for p in pieces]
 panels=[p for p in shells if not any(q.area>p.area+.01 and q.buffer(.0001).covers(p) for q in shells)]
 material=unary_union([p for p in pieces if any(p.exterior.equals(q.exterior) for q in panels)])
 assert material.buffer(-.499).covers(actual),'Outline outside panel clearance'
 separation=None
 if plan['sd_regions']:
  sd=actual.intersection(records(plan['sd_regions']).buffer(.025));main=actual.difference(records(plan['sd_regions']).buffer(.025))
  separation=sd.distance(main);assert separation>=.499,'SD outline merged with jack/SUN outline'
  assert len(list(sd.geoms))==1 if sd.geom_type=='MultiPolygon' else True
 onoff_gap=None
 if plan['onoff_regions']:
  onoff_mask=records(plan['onoff_regions']).buffer(.025)
  onoff=actual.intersection(onoff_mask);rest=actual.difference(onoff_mask)
  onoff_gap=onoff.distance(rest);assert onoff_gap>=.499,'ON/OFF priority group merged with jack group'
  assert onoff.geom_type=='Polygon','Merged ON/OFF outline is fragmented'
  envelope=records(plan['onoff_envelope'])
  from shapely.geometry import Point
  assert envelope.geom_type=='Polygon' and envelope.covers(Point(267.3205917674055,-112.23164198723833)) and envelope.covers(Point(275.28918519167,-115.13197280264))
 report.append({'sketch':after['name'],'cutouts_preserved':True,'icon_layout_verified':True,'labels_verified':True,'sd_outline_gap_mm':round(separation,4) if separation is not None else None,'onoff_priority_gap_mm':round(onoff_gap,4) if onoff_gap is not None else None,'text_circles':plan['text_count']})
 print(report[-1])
Path('hardware/housing/exports/HoleOutlines/geometry-validation.json').write_text(json.dumps(report,indent=2)+'\n')
