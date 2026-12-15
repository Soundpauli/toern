"""Validate the native alternative engraving and unchanged manufacturing contours."""
from pathlib import Path
import collections,importlib.util,json,math,sys
from shapely.geometry import Polygon,Point
from shapely.ops import unary_union
HERE=Path(__file__).resolve().parent;LEGACY=HERE.parent/'HoleOutlines'
sys.path.insert(0,str(HERE.parent));import nest_plate as n
from desktop_connector_clearance import cut_curve
sys.path.insert(0,str(LEGACY));from curve_keys import curve_key as key
sp=importlib.util.spec_from_file_location('housing',HERE.parents[3]/'tools/board-explorer/build-housing.py');m=importlib.util.module_from_spec(sp);sp.loader.exec_module(m)
sp=importlib.util.spec_from_file_location('top',LEGACY/'add-top-icons.py');top=importlib.util.module_from_spec(sp);sp.loader.exec_module(top)
a=json.load(open(HERE.parents[1]/'32_16/maritime/source/fusion_geometry.json'));b=json.load(open(HERE.parent/'fusion_geometry.json'));plans=json.load(open(HERE/'outlines.json'));layout=json.load(open(HERE/'layout-reference.json'));placement=json.load(open(HERE/'placement.json'))
assert not (HERE/'mapping-correction-pending').exists(),'Waiting for corrected Touch 1 / Touch 2 source update'
assert b.get('artwork_variant')=='default'
report={'artwork_variant':'default','cuts_and_cable_slits_preserved':True,'encoder_artwork':False,'touch_circles':True,'sketches':[]}
for old,s in zip(a['sketches'],b['sketches']):
 assert old['name']==s['name']
 cuts=lambda z:collections.Counter(key(cut_curve(c)) for c in z['curves'] if not c['fixed'] and not c['construction'])
 assert cuts(old)==cuts(s),'Cut geometry changed: '+s['name']
 p=next(x for x in plans['sketches'] if x['name']==s['name'])
 actual=collections.Counter(key(c) for c in s['curves'] if c['fixed'] and not c['construction'])
 expected=collections.Counter(key(c) for c in p['fixed_reference']+p['outline_curves'])
 assert actual==expected,'Native engraving differs: '+s['name']
 for t in s['texts']:
  ref=next(x for x in p['text_reference'] if x['text']==t['text'])
  assert collections.Counter(key(c) for c in t['curves'])==collections.Counter(key(c) for c in ref['curves']),t['text']+' position differs'
 paths=[n.points(top.full_curve(c) if len(c.get('start',c.get('center',[])))==2 else c) for c in p['outline_curves']]
 actual_region=m.engraving_regions(paths,tolerance=.000001)
 expected_region=unary_union([Polygon(r['outer'],r['holes']) for r in p['regions']]);deviation=actual_region.symmetric_difference(expected_region).area
 assert deviation<max(.6,expected_region.area*.015),(s['name'],deviation)
 ref=next(z for z in layout['sketches'] if z['name']==s['name'])
 assert not any('encoder' in i for i in ref['icons'])
 if s['name']=='COMMON':
  icons={i['touch']:i for i in ref['icons'] if 'touch' in i}
  assert {k:i['angle_deg'] for k,i in icons.items()}=={1:180,2:0,4:180,5:0}
  assert {k:i['symbol'] for k,i in icons.items()}=={1:'touch1-menu',2:'touch2-eye',4:'touch4-heart',5:'touch5-fn'}
 else:
  assert any(i['name']=='clock' for i in ref['icons']) and not any(i['name']=='hourglass' for i in ref['icons'])
  assert next(i for i in ref['icons'] if i.get('touch')==3)['symbol']=='touch3-REC'
  movement=next(z for z in placement['text_moves'] if z['sketch']==s['name']);assert math.isclose(movement['center_mm'][0],275.28918519167)
  assert math.isclose(movement['center_mm'][1],-111.13197280264)
 report['sketches'].append({'name':s['name'],'cut_curves':sum(cuts(s).values()),'engraving_curves':sum(actual.values()),'fitted_stroke_deviation_mm2':deviation})
(HERE/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
