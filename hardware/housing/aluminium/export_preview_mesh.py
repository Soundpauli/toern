"""Tessellate A02 STEP for the inline preview; no source CAD models are bundled."""
from pathlib import Path
import cadquery as cq,json
H=Path(__file__).resolve().parent;D=H/'draft'
a=cq.importers.importStep(str(D/'enclosure-formed.step')).val();parts=[]
solids=a.Solids();assert len(solids)==11,'Expected shells, acrylic, four screws and four nuts only'
for i,s in enumerate(solids):
 v,f=s.tessellate(.35,.25);unique=[];index={};mapping=[]
 for vv in v:
  x,y,z=vv.toTuple();p=(round(x-111,3),round(z,3),round(-y+8.56,3))
  if p not in index:index[p]=len(unique);unique.append(p)
  mapping.append(index[p])
 faces=[]
 for tri in f:
  tri=[mapping[x] for x in tri]
  if len(set(tri))==3:faces.extend(tri)
 kind=i if i<3 else (3 if i<7 else 4)
 name=['Upper shell','Lower tray','Acrylic window','Outside window screw','Underside window nut'][kind]
 parts.append({'name':name,'kind':kind,'p':[x for p in unique for x in p],'i':faces})
(D/'preview-mesh.json').write_text(json.dumps(parts,separators=(',',':')))
print('Exported',len(parts),'parts; no PCB spacers or window columns.')
