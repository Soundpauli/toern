"""Synchronize native default desktop PJ392A holes and export its source archive."""
from pathlib import Path
import collections, importlib.util, json, traceback
import adsk.core
import adsk.fusion

HERE=Path(__file__).resolve().parent
OUT=HERE.parent
HOUSING=OUT.parent

def run(context):
    app=adsk.core.Application.get()
    try:
        design=adsk.fusion.Design.cast(app.activeProduct)
        assert design and app.activeDocument.name.startswith('toern_final_v3_v118'), 'Open toern_final_v3_v118 first'
        root=design.rootComponent
        spec=importlib.util.spec_from_file_location('desktop_export',str(OUT/'IconScaleUpdate/IconScaleUpdate.py'))
        exporter=importlib.util.module_from_spec(spec);spec.loader.exec_module(exporter)
        checks=[]
        for name in ['32_16','16_16']:
            sketch=next(s for s in root.sketches if s.name==name)
            before=exporter.record(sketch)
            circles=[c for c in sketch.sketchCurves.sketchCircles if not c.isConstruction and not c.isFixed and (abs(c.radius-.315)<1e-6 or abs(c.radius-.425)<1e-6)]
            assert len(circles)==4,(name,len(circles))
            centres=[]
            for circle in circles:
                point=circle.centerSketchPoint.geometry
                centres.append([point.x*10,point.y*10])
                circle.radius=.425
            after=exporter.record(sketch)
            def normalized(record):
                curves=[]
                for c in record['curves']:
                    if c['type']=='Circle3D' and not c['fixed'] and not c['construction'] and abs(c['radius']-3.15)<1e-5:c={**c,'radius':4.25}
                    curves.append(json.dumps(c,sort_keys=True))
                return collections.Counter(curves)
            assert normalized(before)==normalized(after), 'Unexpected geometry change: '+name
            assert before['texts']==after['texts'], 'Text changed: '+name
            checks.append({'sketch':name,'diameter_mm':8.5,'centres_mm':centres})
        design.computeAll()
        for sketch in root.sketches:sketch.isVisible=sketch.name in ['COMMON','32_16']
        for occurrence in root.occurrences:occurrence.isLightBulbOn=False
        for body in root.bRepBodies:body.isVisible=False
        camera=app.activeViewport.camera
        camera.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation
        camera.isPerspective=False;camera.isFitView=True
        app.activeViewport.camera=camera;adsk.doEvents();app.activeViewport.refresh()
        data={'document':app.activeDocument.name,'artwork_variant':'default','default_layout':'32_16','available_sketches':[s.name for s in root.sketches],'sketches':[exporter.record(s) for s in root.sketches if s.name.upper() in ['COMMON','16_16','32_16']]}
        (OUT/'fusion_geometry.json').write_text(json.dumps(data,indent=2)+'\n')
        assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(str(HOUSING/'32_16/toern_default.f3d')))
        app.activeDocument.save('Synchronize desktop PJ392A M8 mounting holes to diameter 8.5 mm; preserve centres and engraving')
        (HERE/'result.json').write_text(json.dumps({'document':app.activeDocument.name,'native_archive':'32_16/toern_default.f3d','checks':checks,'exported':True},indent=2)+'\n')
        app.userInterface.messageBox('Native desktop sketches updated: 4 x diameter 8.5 mm in each size. Default F3D and geometry exported. COMMON + 32_16 shown.')
    except:
        (HERE/'error.txt').write_text(traceback.format_exc())
        app.userInterface.messageBox(traceback.format_exc())
