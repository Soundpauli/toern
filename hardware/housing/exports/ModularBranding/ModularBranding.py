"""Restore exact original native glyph outlines, avoiding copied SketchText scaling."""
import adsk.core,adsk.fusion,json,traceback
from pathlib import Path
HERE=Path(__file__).parent;HOUSING=HERE.parents[1]
def run(context):
 app=adsk.core.Application.get();sk=None
 try:
  d=adsk.fusion.Design.cast(app.activeProduct);root=d.rootComponent;sk=next(s for s in root.sketches if s.name=='modular');ex=d.exportManager
  backup=Path('/tmp/toern-before-text-restore-20261209.f3d')
  if not backup.exists():assert ex.execute(ex.createFusionArchiveExportOptions(str(backup)))
  if not sk.attributes.itemByName('TOERN','originalGlyphsRestored'):
   assert sk.sketchTexts.count==6
   options=app.importManager.createDXF2DImportOptions(str(HERE/'original-label-outlines.dxf'),root.xYConstructionPlane);options.isSingleSketchResult=True;options.isViewFit=False
   imported=app.importManager.importToTarget2(options,root);temp=adsk.fusion.Sketch.cast(imported.item(0));curves=list(temp.sketchCurves);assert len(curves)>50
   entities=adsk.core.ObjectCollection.create()
   for c in curves:entities.add(c)
   sk.isComputeDeferred=True
   for t in list(sk.sketchTexts):assert t.deleteMe()
   copied=temp.copy(entities,adsk.core.Matrix3D.create(),sk)
   sk.isComputeDeferred=False;assert copied.count>=len(curves);assert temp.deleteMe()
   sk.attributes.add('TOERN','originalGlyphsRestored','Exact original modular-fusion-lettering.json / production DXF vectors; six label outlines')
  assert sk.sketchTexts.count==0 and root.occurrences.count==0
  assert sk.attributes.itemByName('TOERN','cableR1Dec09')
  assert ex.execute(ex.createFusionArchiveExportOptions(str(HOUSING/'32_16/toern_default.f3d')))
  assert app.activeDocument.save('Restore original exact label glyph outlines and sizes; retain cable passage adjustment')
  (HERE/'text-restore-result.json').write_text(json.dumps({'complete':True,'exact_original_glyph_outlines':True,'cable_edit_preserved':True,'sketch_only':True},indent=2)+'\n')
  app.userInterface.messageBox('Restored original exact label outlines and sizes from the native lettering source. Cable-hole edit preserved. Saved Fusion document and local F3D.')
 except:
  if sk:sk.isComputeDeferred=False
  (HERE/'text-restore-error.txt').write_text(traceback.format_exc());app.userInterface.messageBox(traceback.format_exc())
