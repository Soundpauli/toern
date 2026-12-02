"""Restore approved line arrows and place the smaller, outlined MIDI mark."""
import json,sys,copy
from pathlib import Path
HERE=Path(__file__).resolve().parent;sys.path.insert(0,str(HERE))
from curve_keys import curve_key

def main():
 p=HERE/'layout-reference.json';layout=json.loads(p.read_text());spec=json.load(open(HERE/'panel-symbols.json'));history=json.load(open(HERE/'artwork-history-keys.json'))
 for sk in layout['sketches']:
  if sk['name']=='COMMON':continue
  io=[i for i in sk['icons'] if i['name'] in ('audio-in','audio-out')];midi=next(i for i in sk['icons'] if i['name']=='midi')
  removed={j for i in [*io,midi] for j in i['curve_indices']};history[sk['name']]+=[repr(curve_key(sk['curves'][j])) for j in removed]
  kept=[j for j in range(len(sk['curves'])) if j not in removed];remap={j:k for k,j in enumerate(kept)};sk['curves']=[sk['curves'][j] for j in kept]
  for i in sk['icons']:i['curve_indices']=[remap[j] for j in i['curve_indices'] if j in remap]
  for icon in io:
   curves=copy.deepcopy(spec['line_icons'][sk['name']][icon['name']]['curves']);first=len(sk['curves']);sk['curves']+=curves;icon.update(symbol='original-arrow',curve_indices=list(range(first,len(sk['curves']))));history[sk['name']]+=[repr(curve_key(c)) for c in curves]
  m=spec['midi_layout'][sk['name']];curves=copy.deepcopy(m['source_curves']);cx,cy=m['source_center'];dx,dy=m['offset_mm'];scale=m['scale']
  def position(p):return [cx+(p[0]-cx)*scale+dx,cy+(p[1]-cy)*scale+dy,*p[2:]]
  for c in curves:
   for key in ('start','end','center','mid'):
    if key in c:c[key]=position(c[key])
   if 'points' in c:c['points']=[position(q) for q in c['points']]
   if 'radius' in c:c['radius']*=scale
  first=len(sk['curves']);sk['curves']+=curves;midi.update(center=[cx+dx,cy+dy],circle_radius=m['circle_radius'],size_scale=scale,last_move_mm={'outside_down':m['outside_down_mm']},curve_indices=list(range(first,len(sk['curves']))));history[sk['name']]+=[repr(curve_key(c)) for c in curves]
  print(sk['name'],'arrows restored; MIDI centre',midi['center'])
 p.write_text(json.dumps(layout,indent=2)+'\n');(HERE/'artwork-history-keys.json').write_text(json.dumps({k:sorted(set(v)) for k,v in history.items()},indent=2)+'\n')
if __name__=='__main__':main()
