from pathlib import Path
import cadquery as cq,json
H=Path(__file__).resolve().parent;D=H/'draft'
cache=H/'source/revJ-current.brep'
if cache.exists():pcb=cq.Shape.importBrep(str(cache))
else:
 pcb=cq.importers.importStep(str(H/'source/revJ-current.step')).val();pcb.exportBrep(str(cache))
print('Loaded current revJ full assembly:',len(pcb.Solids()),'solids',flush=True)
report=[]
for name in ['upper-shell','lower-tray','acrylic-window']:
 s=cq.importers.importStep(str(D/(name+'.step'))).val();hit=s.intersect(pcb);v=hit.Volume()
 regions=[]
 for solid in hit.Solids():
  b=solid.BoundingBox();regions.append({'volume_mm3':solid.Volume(),'bounds_mm':[b.xmin,b.ymin,b.zmin,b.xmax,b.ymax,b.zmax]})
 report.append({'part':name,'overlap_with_full_revJ_mm3':v,'pass':v<1e-4,'regions':regions});print(name,v,flush=True)
(D/'full-pcb-clearance.json').write_text(json.dumps(report,indent=2))
