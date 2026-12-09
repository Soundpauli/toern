"""Raise cable opening 0.9 mm and use rectangular R1 corners."""
import adsk.core,adsk.fusion,json,traceback
from pathlib import Path
HERE=Path(__file__).parent;HOUSING=HERE.parents[1]
def run(context):
 app=adsk.core.Application.get();sk=None
 try:
  d=adsk.fusion.Design.cast(app.activeProduct);root=d.rootComponent;assert root.occurrences.count==0
  sk=next(s for s in root.sketches if s.name=='modular');ex=d.exportManager
  backup=Path('/tmp/toern-before-cable-r1-20261209.f3d')
  if not backup.exists():assert ex.execute(ex.createFusionArchiveExportOptions(str(backup)))
  existingArcs=[c for c in sk.sketchCurves.sketchArcs if abs(c.radius-.1)<1e-5 and 1.1<c.centerSketchPoint.geometry.x<2.5 and 11<c.centerSketchPoint.geometry.y<12]
  if len(existingArcs)<3:
   old=[]
   for c in sk.sketchCurves:
    if c.isConstruction:continue
    ev=c.geometry.evaluator;ok,a,b=ev.getParameterExtents();assert ok;ok,pts=ev.getStrokes(a,b,.001);assert ok
    if all(.6249<=p.x<=2.5751 and 10.9999<=p.y<=11.9901 for p in pts):old.append(c)
   assert len(old)==8,len(old)
   opts=app.importManager.createDXF2DImportOptions(str(HERE/'cable-current.dxf'),root.xYConstructionPlane);opts.isSingleSketchResult=True;opts.isViewFit=False
   imported=app.importManager.importToTarget2(opts,root);temp=adsk.fusion.Sketch.cast(imported.item(0))
   assert temp.sketchCurves.count==13,temp.sketchCurves.count
   entities=adsk.core.ObjectCollection.create()
   for c in temp.sketchCurves:entities.add(c)
   sk.isComputeDeferred=True
   for c in old:assert c.deleteMe()
   result=temp.copy(entities,adsk.core.Matrix3D.create(),sk);assert result.count>=13
   sk.isComputeDeferred=False;assert temp.deleteMe()
   sk.attributes.add('TOERN','cableR1Dec09','18.25,115.4;15x9;R1')
  for tempSketch in list(root.sketches):
   if 'cable-current' in tempSketch.name:assert tempSketch.deleteMe()
  sk.attributes.add('TOERN','cableR1Dec09','18.25,115.4;15x9;R1')
  arcs=[c for c in sk.sketchCurves.sketchArcs if abs(c.radius-.1)<1e-5 and 1.1<c.centerSketchPoint.geometry.x<2.5 and 11<c.centerSketchPoint.geometry.y<12]
  assert len(arcs)>=3,len(arcs)
  spec=json.loads((HOUSING/'exports/ModularPanel/panel_spec.json').read_text());sk.attributes.add('TOERN','specification',json.dumps(spec))
  assert sk.sketchTexts.count==6 and root.bRepBodies.count==0
  assert ex.execute(ex.createFusionArchiveExportOptions(str(HOUSING/'32_16/toern_default.f3d')))
  assert app.activeDocument.save('Move matrix cable passage up 0.9 mm and use 1 mm corner radii; preserve cutting layout')
  (HERE/'cable-r1-result.json').write_text(json.dumps({'complete':True,'centre_mm':[18.25,115.4],'size_mm':[15,9],'radius_mm':1,'bounds_mm':[10.75,110.9,25.75,119.9],'native_cut_segments':13,'merged_with_clamp':True,'sketch_only':True},indent=2)+'\n')
  app.userInterface.messageBox('Saved: cable opening up 0.9 mm, 15 x 9 mm, R1 rectangular corners. Sketch-only cutting layout retained.')
 except:
  if sk:sk.isComputeDeferred=False
  (HERE/'cable-r1-error.txt').write_text(traceback.format_exc());app.userInterface.messageBox(traceback.format_exc())
