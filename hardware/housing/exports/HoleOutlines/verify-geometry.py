import json,sys,math,importlib.util,collections
from pathlib import Path
from shapely.geometry import Polygon
from shapely.ops import unary_union,polygonize
from shapely import affinity
sys.path.insert(0,'hardware/housing/exports');import nest_plate as n
sys.path.insert(0,'hardware/housing/exports/HoleOutlines');from curve_keys import curve_key as key
mod=importlib.util.spec_from_file_location('build','tools/board-explorer/build-housing.py');b=importlib.util.module_from_spec(mod);mod.loader.exec_module(b)
old=json.load(open(sys.argv[1] if len(sys.argv)>1 else '/tmp/panel_before_touch_icons.json'))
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
  from shapely.geometry import Point
  sun=next(i for i in icons if i['name']=='sun')
  sun_glyph=b.engraving_regions([n.points(plan['fixed_reference'][j]) for j in sun['curve_indices']],tolerance=.000001)
  assert sun_glyph.covers(Point(*sun['center'])),'SUN centre is not filled'
  hourglass=next(i for i in icons if i['name']=='hourglass');cx,cy=hourglass['center']
  glyph=b.engraving_regions([n.points(plan['fixed_reference'][j]) for j in hourglass['curve_indices']],tolerance=.000001)
  normalized=affinity.affine_transform(glyph,[-1,0,0,-1,cx,cy])
  reference=records(json.load(open('hardware/housing/exports/HoleOutlines/panel-symbols.json'))['hourglass']['regions'])
  assert normalized.symmetric_difference(reference).area<max(.05,reference.area*.02),'Hourglass differs from reference'
  io_spec=json.load(open('hardware/housing/exports/HoleOutlines/panel-symbols.json'))
  for icon in (i for i in icons if i['name'] in ('audio-in','audio-out')):
   assert icon['symbol']=='original-arrow'
   wanted=io_spec['line_icons'][after['name']][icon['name']]['curves']
   actual=[plan['fixed_reference'][j] for j in icon['curve_indices']]
   assert collections.Counter(key(c) for c in actual)==collections.Counter(key(c) for c in wanted),'Line arrow was not restored exactly'
  midi=next(i for i in icons if i['name']=='midi');m=io_spec['midi_layout'][after['name']]
  old_glyph=b.engraving_regions([n.points(c) for c in m['source_curves']],tolerance=.000001)
  expected=affinity.translate(affinity.scale(old_glyph,m['scale'],m['scale'],origin=tuple(m['source_center'])),*m['offset_mm'])
  new_glyph=b.engraving_regions([n.points(plan['fixed_reference'][j]) for j in midi['curve_indices']],tolerance=.000001)
  assert expected.symmetric_difference(new_glyph).area<.001,'MIDI scaling or position changed'
  assert math.dist(midi['center'],[a+b for a,b in zip(m['source_center'],m['offset_mm'])])<1e-8
  assert midi['circle_radius']==m['circle_radius']
  trio=[i['circle_radius'] for i in icons if i['name'] in ('microphone','sun','audio-in')]
  assert len(set(trio))==1
 else:
  branding_path=Path('hardware/housing/exports/HoleOutlines/front-branding.json')
  if branding_path.exists():
   branding=json.load(open(branding_path));expected_brand=records(branding['regions'])
   present=collections.Counter(key(c) for c in after['curves'] if c['fixed'] and not c['construction'])
   assert all(present[k]>=v for k,v in collections.Counter(key(c) for c in branding['curves']).items()),'Front branding curves missing'
   assert expected_brand.distance(unary_union([n.line(c) for c in cuts(after)]))>=.499,'Front branding too close to panel edge'
   assert branding['font']=='Space Grotesk Regular' and branding['text']=='warft_labs'
  icons=[i for i in plan['icons_metadata'] if 'encoder' in i]
  assert [i['name'] for i in icons]==[i['name'] for i in json.load(open('hardware/housing/exports/HoleOutlines/top-icons.json'))['icons']]
  assert len(set(i['circle_radius'] for i in icons))==1
  from shapely.geometry import Point
  glyphs=[]
  spec=json.load(open('hardware/housing/exports/HoleOutlines/top-icons.json'))
  for icon,reference,angle in zip(icons,spec['icons'],spec['angles_deg']):
   x,y=icon['center'];ax,ay=icon['anchor']
   assert abs(math.dist((x,y),(ax,ay))-16)<1e-8
   assert abs((math.degrees(math.atan2(x-ax,-(y-ay)))%360)-angle)<1e-8
   paths=[n.points(plan['fixed_reference'][j]) for j in icon['curve_indices']]
   glyph=b.engraving_regions(paths,tolerance=.000001);glyphs.append(glyph)
   normalized=affinity.affine_transform(glyph,[0,-1,1,0,y,-x]);reference_shape=records(reference['regions'])
   assert normalized.symmetric_difference(reference_shape).area<max(.05,reference_shape.area*.02),'Glyph differs from supplied reference'
   bounds=glyph.bounds;assert abs(max(bounds[2]-bounds[0],bounds[3]-bounds[1])-reference.get('display_size_mm',6.4512))<.04
   assert glyph.distance(Point(ax,ay).buffer(11.1))>=.499,'Icon intersects knob envelope'
   assert glyph.distance(unary_union([n.line(c) for c in cuts(after)]))>=.499
   intended=records(plan['regions'])
   contours=[intended] if intended.geom_type=='Polygon' else list(intended.geoms)
   assert any(Polygon(q.exterior).covers(Point(x,y)) and Polygon(q.exterior).covers(Point(ax,ay)) for q in contours),'Icon outline does not merge with its knob'
  assert plan['merged_contours']==9,'Unexpected top contour groups'

 touch_spec=json.load(open('hardware/housing/exports/HoleOutlines/touch-icons.json'))
 touch_icons=[i for i in plan['icons_metadata'] if 'touch' in i]
 assert {i['touch'] for i in touch_icons}==({1,2,4,5} if after['name']=='COMMON' else {3})
 from shapely.geometry import Point
 intended=records(plan['regions']);contours=[intended] if intended.geom_type=='Polygon' else list(intended.geoms)
 for icon in touch_icons:
  assert icon['circle_radius']==touch_spec['circle_radius_mm']
  x,y=icon['center'];ax,ay=icon['anchor'];dx=x-ax;dy=y-ay
  if icon['frame']=='top':right,up=-dy,dx;matrix=[0,-1,1,0,y,-x]
  elif icon['frame']=='bezel':right,up=dx,-dy;matrix=[1,0,0,-1,-x,y]
  else:right,up=dx,dy;matrix=[1,0,0,1,-x,-y]
  placement=touch_spec.get('placement_overrides',{}).get(str(icon['touch']),{})
  assert abs((math.degrees(math.atan2(up,right))-placement.get('angle_deg',35)+180)%360-180)<1e-8 and abs(math.hypot(dx,dy)-placement.get('radial_distance_mm',8))<1e-8
  paths=[n.points(plan['fixed_reference'][j]) for j in icon['curve_indices']]
  glyph=b.engraving_regions(paths,tolerance=.000001)
  assert glyph.distance(Point(ax,ay).buffer(4.75))>=.499,'Touch icon intersects stud'
  assert glyph.distance(unary_union([n.line(c) for c in cuts(after)]))>=.499,'Touch icon too close to cutout'
  reference=next(i for i in touch_spec['icons'] if i['touch']==icon['touch'])
  normalized=affinity.affine_transform(glyph,matrix);ref_shape=records(reference['regions'])
  assert normalized.symmetric_difference(ref_shape).area<max(.05,ref_shape.area*.02),'Touch glyph differs from reference'
  assert any(Polygon(q.exterior).covers(Point(x,y)) and Polygon(q.exterior).covers(Point(ax,ay)) for q in contours),'Touch outline does not merge'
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
