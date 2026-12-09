"""Keep housing as cutting sketches; export the reusable revJ PCB separately."""
import adsk.core,adsk.fusion,json,traceback
from pathlib import Path
HERE=Path(__file__).parent
HOUSING=HERE.parents[1]
REPO=HOUSING.parents[1]
def run(context):
 app=adsk.core.Application.get();ui=app.userInterface;report={}
 try:
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  assert app.activeDocument.name.startswith('toern_final_v3_v118')
  ex=design.exportManager
  backup=Path('/tmp/toern-before-sketch-only-20261209.f3d')
  if not backup.exists():assert ex.execute(ex.createFusionArchiveExportOptions(str(backup)))
  stack=next((o for o in root.occurrences if o.component.name=='MODULAR_CURRENT_20261209'),None)
  pcbPath=REPO/'hardware/PCB/toern_revJ/toern_pcb_3d'
  if stack:
   pcb=next(o for o in stack.component.occurrences if o.component.name=='CURRENT_REVJ_PCB_REFERENCE')
   assert ex.execute(ex.createFusionArchiveExportOptions(str(pcbPath.with_suffix('.f3d')),pcb.component))
   assert ex.execute(ex.createSTEPExportOptions(str(pcbPath.with_suffix('.step')),pcb.component))
  assert pcbPath.with_suffix('.f3d').exists() and pcbPath.with_suffix('.step').exists()
  for occurrence in list(root.occurrences):assert occurrence.deleteMe()
  for body in list(root.bRepBodies):assert body.deleteMe()
  for sketch in list(root.sketches):
   sketch.isVisible=False
   if sketch.name.startswith(('modular_before_','modular_front_before_','modular_clearances')):assert sketch.deleteMe()
  base=next(s for s in root.sketches if s.name=='modular')
  oldCover=next(s for s in root.sketches if s.name=='modular_front');assert oldCover.deleteMe()
  options=app.importManager.createDXF2DImportOptions(str(HERE/'matrix-cover-cutting-layout.dxf'),root.xYConstructionPlane)
  options.layers=['SCHNITT'];options.isSingleSketchResult=True;options.isViewFit=False
  imported=app.importManager.importToTarget2(options,root);assert imported.count==1
  cover=adsk.fusion.Sketch.cast(imported.item(0));cover.name='modular_front'
  cover.attributes.add('TOERN','cutting_layout','Side by side: cover lower-left 186.5,0 mm; 4 mm panel gap')
  for s in [base,cover]:
   s.isVisible=True;s.arePointsShown=False;s.areConstraintsShown=False;s.areDimensionsShown=False
  assert root.occurrences.count==0 and root.bRepBodies.count==0
  assert base.sketchTexts.count==6
  bb=cover.sketchCurves.item(0).boundingBox.copy()
  for curve in cover.sketchCurves:bb.combine(curve.boundingBox)
  assert abs(bb.minPoint.x*10-186.5)<.01 and abs(bb.minPoint.y*10)<.01,(bb.minPoint.x,bb.minPoint.y)
  camera=app.activeViewport.camera
  camera.eye=adsk.core.Point3D.create(17.925,6.425,70);camera.target=adsk.core.Point3D.create(17.925,6.425,0);camera.upVector=adsk.core.Vector3D.create(0,1,0);camera.isPerspective=False;camera.viewExtents=23
  app.activeViewport.camera=camera;app.activeViewport.refresh();adsk.doEvents()
  assert ex.execute(ex.createFusionArchiveExportOptions(str(HOUSING/'32_16/toern_default.f3d')))
  assert app.activeDocument.save('Housing cutting sketches only: modular frontplate and matrix cover side by side; PCB exported separately')
  report={'complete':True,'housing_occurrences':root.occurrences.count,'housing_bodies':root.bRepBodies.count,'cover_bounds_mm':[bb.minPoint.x*10,bb.minPoint.y*10,bb.maxPoint.x*10,bb.maxPoint.y*10],'gap_mm':4,'editable_original_font_labels':base.sketchTexts.count,'pcb_files':[str(pcbPath.with_suffix(ext)) for ext in ['.f3d','.step']]}
  (HERE/'sketch-only-result.json').write_text(json.dumps(report,indent=2)+'\n')
  ui.messageBox('Saved sketch-only housing: modular frontplate and matrix cover side by side, 4 mm gap. No 3D components remain. Separate toern_pcb_3d.f3d and .step exported.')
 except:
  (HERE/'sketch-only-error.txt').write_text(traceback.format_exc());ui.messageBox(traceback.format_exc())
