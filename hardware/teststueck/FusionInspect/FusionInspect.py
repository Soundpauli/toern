"""Read the live TestStück sketch without changing or saving its geometry."""
from pathlib import Path
import importlib.util,json,traceback
import adsk.core,adsk.fusion
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
def run(context):
 app=adsk.core.Application.get()
 try:
  design=adsk.fusion.Design.cast(app.activeProduct);assert design,'Open the housing document'
  sketch=next(s for s in design.rootComponent.sketches if s.name=='TestStück')
  spec=importlib.util.spec_from_file_location('desktop_export',str(ROOT/'hardware/housing/exports/IconScaleUpdate/IconScaleUpdate.py'))
  exporter=importlib.util.module_from_spec(spec);spec.loader.exec_module(exporter)
  record=exporter.record(sketch)
  record['document']=app.activeDocument.name;record['document_modified']=app.activeDocument.isModified
  record['dimensions']=[{'expression':d.parameter.expression if d.parameter else None,'value_mm':d.parameter.value*10 if d.parameter else None,'type':d.objectType} for d in sketch.sketchDimensions]
  record['constraints']=[{'type':c.objectType} for c in sketch.geometricConstraints]
  record['is_fully_constrained']=sketch.isFullyConstrained
  record['profile_count']=sketch.profiles.count
  (HERE.parent/'source.json').write_text(json.dumps(record,indent=2)+'\n')
  assert sketch.saveAsDXF(str(HERE.parent/'teststueck.dxf'))
  for s in design.rootComponent.sketches:s.isVisible=s==sketch
  camera=app.activeViewport.camera;camera.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation;camera.isPerspective=False;camera.isFitView=True
  app.activeViewport.camera=camera;adsk.doEvents();app.activeViewport.refresh()
  app.userInterface.messageBox('TestStück geometry and dimensions exported for inspection. No sketch geometry changed or saved.')
 except:
  (HERE/'error.txt').write_text(traceback.format_exc());app.userInterface.messageBox(traceback.format_exc())
