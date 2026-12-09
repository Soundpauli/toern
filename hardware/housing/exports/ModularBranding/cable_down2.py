"""Move only the matrix cable passage down 2 mm in the cutting sketch."""
import adsk.core,adsk.fusion,json,traceback,math
from pathlib import Path
HERE=Path(__file__).parent;HOUSING=HERE.parents[1]
def run(context):
 app=adsk.core.Application.get();sk=None
 try:
  d=adsk.fusion.Design.cast(app.activeProduct);root=d.rootComponent;assert root.occurrences.count==0
  sk=next(s for s in root.sketches if s.name=='modular')
  backup=Path('/tmp/toern-before-cable-down2-20261209.f3d');ex=d.exportManager
  if not backup.exists():assert ex.execute(ex.createFusionArchiveExportOptions(str(backup)))
  marker=sk.attributes.itemByName('TOERN','cableDown2Dec09')
  if not marker:
   old=[]
   for c in sk.sketchCurves.sketchLines:
    if c.isConstruction:continue
    pts=[c.startSketchPoint.geometry,c.endSketchPoint.geometry]
    if all(.6249<=p.x<=2.5751 and 11.1999<=p.y<=12.1001 for p in pts):old.append(c)
   assert len(old)>200,len(old)
   sk.isComputeDeferred=True
   for c in old:assert c.deleteMe()
   pt=lambda x,y:adsk.core.Point3D.create(x/10,y/10,0)
   def slot(x,y,w,h):
    r=h/2;o=(w-h)/2
    for a,b in [((x-o,y-r),(x+o,y-r)),((x+o,y+r),(x-o,y+r))]:sk.sketchCurves.sketchLines.addByTwoPoints(pt(*a),pt(*b))
    for cx,sy in [(x+o,y-r),(x-o,y+r)]:sk.sketchCurves.sketchArcs.addByCenterStartSweep(pt(cx,y),pt(cx,sy),math.pi)
   slot(18.25,114.5,15,9);slot(8.75,118.5,5,2.8)
   sk.isComputeDeferred=False;sk.attributes.add('TOERN','cableDown2Dec09','18.25,114.5;15x9')
  arcs=[c for c in sk.sketchCurves.sketchArcs if abs(c.radius-.45)<1e-6 and abs(c.centerSketchPoint.geometry.y-11.45)<1e-6]
  assert len(arcs)==2,len(arcs)
  for c in arcs:assert abs(c.centerSketchPoint.geometry.x-1.525)<1e-6 or abs(c.centerSketchPoint.geometry.x-2.125)<1e-6
  spec=json.loads((HOUSING/'exports/ModularPanel/panel_spec.json').read_text());sk.attributes.add('TOERN','specification',json.dumps(spec))
  assert sk.sketchTexts.count==6 and root.bRepBodies.count==0
  assert ex.execute(ex.createFusionArchiveExportOptions(str(HOUSING/'32_16/toern_default.f3d')))
  assert app.activeDocument.save('Move matrix cable passage down 2 mm; preserve clamp mounting slot and side-by-side cutting layout')
  (HERE/'cable-down2-result.json').write_text(json.dumps({'complete':True,'centre_mm':[18.25,114.5],'size_mm':[15,9],'bounds_mm':[10.75,110,25.75,119],'mounting_slot_preserved':True,'sketch_only':True},indent=2)+'\n')
  app.userInterface.messageBox('Saved: matrix cable passage moved down 2 mm. Centre (18.25,114.5), 15 x 9 mm. Clamp mounting slot preserved separately. Sketch-only side-by-side layout retained.')
 except:
  if sk:sk.isComputeDeferred=False
  (HERE/'cable-down2-error.txt').write_text(traceback.format_exc());app.userInterface.messageBox(traceback.format_exc())
