"""Apply supplier-based connector clearances to sketches, solid and local archive."""
import json, math, traceback
from pathlib import Path
import adsk.core
import adsk.fusion

def run(context):
    app=adsk.core.Application.get()
    try:
        housing=Path(__file__).resolve().parents[2]
        spec=json.loads((housing/'exports/ModularPanel/panel_spec.json').read_text())
        updates=spec['connector_hole_updates']
        design=adsk.fusion.Design.cast(app.activeProduct)
        root=design.rootComponent
        base=next(o.component for o in root.allOccurrences if o.component.name=='BASE_PANEL_REFERENCE_2mm')
        def near(circle,x,y):
            c=circle.centerSketchPoint.geometry
            return math.hypot(c.x-x/10,c.y-y/10)<.0001
        for sketch in [next(s for s in root.sketches if s.name=='modular'),next(s for s in base.sketches if s.name=='BASE_PANEL_REFERENCE_2mm_profile')]:
            for item in updates:
                x,y=item['center_mm']
                circles=[c for c in sketch.sketchCurves.sketchCircles if near(c,x,y) and not c.isConstruction]
                assert len(circles)==1,(sketch.name,item,len(circles))
                circles[0].radius=item['diameter_mm']/20
        design.computeAll();adsk.doEvents()
        def radii(item):
            x,y=item['center_mm'];result=[]
            for body in base.bRepBodies:
                for face in body.faces:
                    c=adsk.core.Cylinder.cast(face.geometry)
                    if c and math.hypot(c.origin.x-x/10,c.origin.y-y/10)<.0001:result.append(c.radius*10)
            return result
        missing=[item for item in updates if not any(abs(r-item['diameter_mm']/2)<.001 for r in radii(item))]
        if missing:
            visibility=[(o,o.isLightBulbOn) for o in root.allOccurrences if o.component==base or o.component.name=='MODULAR_STACK_REFERENCE']
            for o,_ in visibility:o.isLightBulbOn=True
            for body in base.bRepBodies:body.isLightBulbOn=True
            cut=base.sketches.add(base.xYConstructionPlane);cut.name='CONNECTOR_FIT_CLEARANCE_AUDIT'
            for item in missing:
                x,y=item['center_mm'];cut.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(x/10,y/10,0),item['diameter_mm']/20)
            assert cut.profiles.count==len(missing),(cut.profiles.count,len(missing))
            profiles=adsk.core.ObjectCollection.create()
            for profile in cut.profiles:profiles.add(profile)
            inp=base.features.extrudeFeatures.createInput(profiles,adsk.fusion.FeatureOperations.CutFeatureOperation)
            inp.setDistanceExtent(False,adsk.core.ValueInput.createByReal(-.2));inp.participantBodies=list(base.bRepBodies)
            base.features.extrudeFeatures.add(inp);cut.isVisible=False
            for o,v in visibility:o.isLightBulbOn=v
        checks=[]
        for item in updates:
            values=radii(item);assert any(abs(r-item['diameter_mm']/2)<.001 for r in values),(item,values)
            checks.append({**item,'native_cylinder_radii_mm':values})
        guide=next(s for s in root.sketches if s.name=='modular_clearances')
        for item in updates:
            x,y=item['center_mm']
            for c in guide.sketchCurves.sketchCircles:
                if near(c,x,y) and abs(c.radius*20-item['old_diameter_mm']-3)<.01:c.radius=(item['diameter_mm']+3)/20
        manager=design.exportManager
        assert manager.execute(manager.createFusionArchiveExportOptions(str(housing/'32_16/toern_default.f3d')))
        (Path(__file__).parent/'result.json').write_text(json.dumps({'document':app.activeDocument.name,'checks':checks,'base_solid_verified':True,'local_archive':'32_16/toern_default.f3d'},indent=2)+'\n')
        app.userInterface.messageBox('Verified all 12 resized connector holes in native solid and sketches. Local F3D saved.')
    except Exception:app.userInterface.messageBox(traceback.format_exc())
