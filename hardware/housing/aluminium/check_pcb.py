from pathlib import Path
import cadquery as cq,json
H=Path(__file__).resolve().parent;D=H/'draft'
# Assembly exports and KiCad STEP share the same right-handed reference frame.
pcb=cq.importers.importStep(str(H/'source/revJ-mechanical.step')).val()
report=[]
for name in ['upper-shell','lower-tray','acrylic-window']:
 s=cq.importers.importStep(str(D/(name+'.step'))).val();hit=s.intersect(pcb);v=hit.Volume()
 regions=[]
 for solid in hit.Solids():
  b=solid.BoundingBox();regions.append({'volume_mm3':solid.Volume(),'bounds_mm':[b.xmin,b.ymin,b.zmin,b.xmax,b.ymax,b.zmax]})
 report.append({'part':name,'overlap_with_mechanical_pcb_mm3':v,'pass':v<1e-4,'regions':regions})
(D/'pcb-clearance.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
