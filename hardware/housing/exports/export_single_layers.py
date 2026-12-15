from pathlib import Path
import json,math,collections,os,argparse,shutil
import ezdxf
from desktop_connector_clearance import cut_curve
ROOT=Path(__file__).resolve().parent
DEST=ROOT.parent/'32_16'

def main():
 parser=argparse.ArgumentParser(description='Export laser DXFs from current Fusion geometry (or an explicit snapshot).')
 parser.add_argument('--source',type=Path,help='Geometry snapshot directory; inferred from the variant by default')
 parser.add_argument('--destination',type=Path,default=DEST,help='Default 32_16 housing directory')
 parser.add_argument('--variant',choices=['default','maritime'],default='default')
 args=parser.parse_args()
 source=args.source or (ROOT if args.variant=='default' else DEST/'maritime/source')
 data=json.loads((source/'fusion_geometry.json').read_text())
 assert {s['name'].upper() for s in data['sketches']}=={'COMMON','16_16','32_16'}
 staged=[]
 for s in data['sketches']:
  doc=ezdxf.new('R2010');doc.units=4;doc.header['$MEASUREMENT']=1
  doc.layers.new('SCHNITT',dxfattribs={'color':7})
  doc.layers.new('GRAVUR',dxfattribs={'color':3})
  ms=doc.modelspace();seen=set();removed=0
  curves=[(c,'GRAVUR' if c['fixed'] else 'SCHNITT') for c in s['curves'] if not c['construction']]
  curves.extend((c,'GRAVUR') for text in s['texts'] for c in text['curves'])
  for c,layer in curves:
   t=c['type'];a={'layer':layer}
   if t=='Line3D':
    key=(layer,t,tuple(sorted(tuple(round(v,6) for v in c[k][:2]) for k in ['start','end'])))
    if key in seen:removed+=1;continue
    seen.add(key);ms.add_line(c['start'][:2],c['end'][:2],dxfattribs=a)
   elif t=='Circle3D': ms.add_circle(c['center'][:2],cut_curve(c)['radius'],dxfattribs=a)
   elif t=='Arc3D':
    x,y=c['center'][:2]
    st=math.degrees(math.atan2(c['start'][1]-y,c['start'][0]-x))%360
    en=math.degrees(math.atan2(c['end'][1]-y,c['end'][0]-x))%360
    if c['normal'][2]<0: st,en=en,st
    ms.add_arc((x,y),c['radius'],st,en,dxfattribs=a)
   else:
    pts=[p[:2] for p in c['points']];closed=math.dist(pts[0],pts[-1])<1e-7
    ms.add_lwpolyline(pts[:-1] if closed else pts,close=closed,dxfattribs=a)
  name=s['name'].upper() if s['name'].upper()=='COMMON' else s['name']
  file=ROOT/(name+'.dxf');doc.saveas(file)
  verify=ezdxf.readfile(file);assert not verify.audit().has_errors
  assert len(verify.modelspace())==len(curves)-removed
  print(name,dict(collections.Counter(e.dxf.layer for e in verify.modelspace())),'duplicate lines removed:',removed)
  family=args.destination/('16_16' if name=='16_16' else '')
  if args.variant=='maritime':family=family/'maritime'
  family.mkdir(parents=True,exist_ok=True)
  staged.append((file,family/file.name))
 for file,dest in staged:os.replace(file,dest)
 common=args.destination/('maritime/COMMON.dxf' if args.variant=='maritime' else 'COMMON.dxf')
 small=args.destination/'16_16'/('maritime' if args.variant=='maritime' else '')
 shutil.copy2(common,small/'COMMON.dxf')
 print('Verified all three DXFs and included COMMON with both sizes:',args.variant)
if __name__=='__main__':main()
