"""Read-only manufacturing source audit. Does not generate production cut files."""
from pathlib import Path
import json, re, hashlib, csv
ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def parse(p):
 stack=[[]]
 for t in re.findall(r'"(?:\\.|[^"\\])*"|[()]|[^\s()]+',p.read_text()):
  if t=='(':
   v=[];stack[-1].append(v);stack.append(v)
  elif t==')':stack.pop()
  else:stack[-1].append(json.loads(t) if t.startswith('"') else t)
 assert len(stack)==1
 return stack[0][0]
def children(n,key):return [v for v in n if isinstance(v,list) and v and v[0]==key]
def one(n,key):return next(iter(children(n,key)),[key])[1:]
def main():
 live=json.loads((HERE/'source/live-fusion.json').read_text())
 stored=json.loads((ROOT/'hardware/housing/exports/fusion_geometry.json').read_text())
 checks=[]
 for sk in live['sketches']:
  old=next(x for x in stored['sketches'] if x['name']==sk['name'])
  cuts=lambda s:[c for c in s['curves'] if not c['fixed'] and not c['construction']]
  checks.append({'sketch':sk['name'],'live_curve_count':len(sk['curves']),'stored_curve_count':len(old['curves']),'live_cut_classified_count':len(cuts(sk)),'stored_cut_classified_count':len(cuts(old)),'cut_classification_and_geometry_identical':cuts(sk)==cuts(old)})
 holes=[];files=[]
 for rev in ['toern_revH','toern_revJ']:
  p=ROOT/f'hardware/PCB/{rev}/{rev}.kicad_pcb';files.append({'path':str(p.relative_to(ROOT)),'sha256':sha(p)})
  pcb=parse(p)
  for fp in children(pcb,'footprint'):
   props={x[1]:x[2] for x in children(fp,'property')}
   if 'MountingHole' not in fp[1]:continue
   at=one(fp,'at');x,y=map(float,at[:2]);angle=float(at[2]) if len(at)>2 else 0
   for pad in children(fp,'pad'):
    xy=list(map(float,one(pad,'at')[:2]));drill=one(pad,'drill')
    if xy!=[0.,0.]:raise ValueError('Noncentral mounting pad requires rotation')
    holes.append({'revision':rev,'reference':props.get('Reference'),'pcb_x_mm':x,'pcb_y_mm':y,'drill_mm':float(drill[0]),'coordinate_system':'Native KiCad PCB XY; NOT enclosure coordinates'})
 for rel in ['hardware/housing/exports/fusion_geometry.json','hardware/housing/32_16/toern_default.f3d','hardware/PCB/toern_revJ/toern_revJ.step','tools/board-explorer/assets/housing-32_16.json']:
  p=ROOT/rel;files.append({'path':rel,'sha256':sha(p)})
 presumed=[o['path'] for o in live['occurrences'] if 'ASSUMED' in o['path']]
 report={'release_status':'HOLD — NOT FOR MANUFACTURE','live_document':live['document'],'source_capture_utc':live['captured_utc'],'source_hashes':files,'sketch_comparison':checks,'live_assembly_top_level_components':sorted(set(o['path'].split(':')[0] for o in live['occurrences'])),'explicitly_assumed_assembly_geometry':presumed,'mounting_holes':holes,'blocking_inputs':['Confirm revH or revJ target PCB. Live Fusion assembly uses revH Eurorack reference; inside explorer uses revJ.','Resolve COMMON sketch mismatch before assigning aluminium cuts.','Confirm actual desktop matrix assembly thickness, support locations and encoder socket/header stack. Existing explorer header height is estimated.','Confirm fabricator sheet-metal alloy, temper, thickness, inside bend radius and bend compensation.','Complete aluminium folded assembly, acrylic frame/fastener design, interference and assembly access verification.']}
 (HERE/'source-audit.json').write_text(json.dumps(report,indent=2)+'\n')
 with (HERE/'pcb-mounting-holes-reference.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(holes[0]));w.writeheader();w.writerows(holes)
 text=['ALUMINIUM ENCLOSURE — SOURCE AUDIT','STATUS: HOLD / NOT FOR MANUFACTURE','',f'Live Fusion document: {live["document"]}',f'Captured UTC: {live["captured_utc"]}','','Assembly components:']
 text+=report['live_assembly_top_level_components']
 text+=['','Live/stored desktop source comparison:']+[f'{c["sketch"]}: cut geometry/classification identical = {c["cut_classification_and_geometry_identical"]}; live {c["live_cut_classified_count"]}, stored {c["stored_cut_classified_count"]} cut-classified curves.' for c in checks]
 text+=['','Explicit assumptions in live assembly:']+presumed
 text+=['','Release blockers:']+report['blocking_inputs']
 text+=['','Requirements retained: aluminium enclosure; separate rectangular acrylic matrix cover framed by metal, with screws inserted from outside. Touch/electrical isolation handled by owner.','No production DXF or validated aluminium STEP has been released. The archived live-source.f3d is the unmodified source, not a new aluminium design.','Reference hole CSV uses native PCB coordinates and must not be used to drill an enclosure.','Run: python3 hardware/housing/aluminium/audit_sources.py']
 (HERE/'SOURCE_AUDIT.txt').write_text('\n'.join(text)+'\n')
 print(json.dumps({'status':report['release_status'],'mounting_holes':len(holes),'comparisons':checks},indent=2))
if __name__=='__main__':main()
