import adsk.core, adsk.fusion, importlib.util, json, os, traceback

HOUSING='/Users/jank/git/toern/hardware/housing'
OUT=os.path.join(HOUSING,'exports')
SPEC={'hole_diameter_mm':3.0,'ring_center_diameters_mm':[4.6],'stroke_mm':0.30}

def run(context):
 app=adsk.core.Application.get();ui=app.userInterface
 try:
  module_spec=importlib.util.spec_from_file_location('desktop_export',os.path.join(OUT,'IconScaleUpdate','IconScaleUpdate.py'))
  exporter=importlib.util.module_from_spec(module_spec);module_spec.loader.exec_module(exporter)
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  sketches=[s for s in root.sketches if s.name.upper() in ('COMMON','16_16','32_16')]
  sk=next(s for s in sketches if s.name.upper()=='COMMON')
  # The top control deck has a single 3 mm hole; other COMMON holes are >=5.25 mm.
  holes=[c for c in sk.sketchCurves if isinstance(c,adsk.fusion.SketchCircle)
   and not c.isFixed and not c.isConstruction and abs(c.radius*20-3)<.001]
  assert len(holes)==1,'Expected one 3 mm top-panel hole'
  centre=holes[0].centerSketchPoint.geometry
  before=exporter.record(sk)
  attribute=sk.attributes.itemByName('TOERN','top_hole_engraved_rings_v1')
  outer=[c for c in sk.sketchCurves if isinstance(c,adsk.fusion.SketchCircle)
   and c.isFixed and not c.isConstruction
   and c.centerSketchPoint.geometry.distanceTo(centre)<.00001
   and any(abs(c.radius*10-r)<.001 for r in (3.15,3.45))]
  assert len(outer) in (0,2),'Expected two outlines for the outer ring'
  if outer or not attribute:
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_outer_ring_removal.f3d'))
   for curve in outer:curve.deleteMe()
   if not attribute:
    for diameter in SPEC['ring_center_diameters_mm']:
     for radius in ((diameter-SPEC['stroke_mm'])/2,(diameter+SPEC['stroke_mm'])/2):
      curve=sk.sketchCurves.sketchCircles.addByCenterRadius(centre,radius/10)
      curve.isFixed=True
   design.computeAll()
  after=exporter.record(sk)
  assert before['texts']==after['texts']
  assert [c for c in before['curves'] if not c['fixed']]==[c for c in after['curves'] if not c['fixed']]
  if attribute:attribute.deleteMe()
  sk.attributes.add('TOERN','top_hole_engraved_rings_v1',json.dumps(SPEC))
  result={'document':app.activeDocument.name,'sketches':[exporter.record(s) for s in sketches]}
  with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump(result,f,indent=2)
  report=dict(SPEC,center_mm=exporter.pt(centre),cut_geometry_preserved=True)
  with open(os.path.join(OUT,'top-ring-validation.json'),'w') as f:json.dump(report,f,indent=2)
  assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
  ui.messageBox('Removed the outer top-panel ring. Retained the 4.6 mm centre-diameter ring with 0.30 mm stroke. Fusion archive and geometry exported; cut geometry preserved.')
 except:
  with open('/tmp/toern_top_ring_error.txt','w') as f:f.write(traceback.format_exc())
  ui.messageBox(traceback.format_exc())
