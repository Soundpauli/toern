"""Apply the current merged matrix cable contour and save the local Fusion archive."""
import json,traceback
from pathlib import Path
import adsk.core
import adsk.fusion

def run(context):
    app=adsk.core.Application.get()
    try:
        housing=Path(__file__).resolve().parents[2]
        spec=json.loads((housing/'exports/ModularPanel/panel_spec.json').read_text())
        x,y,w,h=spec['matrix_cable_slot_mm'];contour=spec['matrix_cable_cut_contour_mm']
        design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
        sketch=next(s for s in root.sketches if s.name=='modular')
        marker=sketch.attributes.itemByName('TOERN','matrixCableSlot');old=json.loads(marker.value)
        base=next(o.component for o in root.allOccurrences if o.component.name=='BASE_PANEL_REFERENCE_2mm')
        def outline(target):
            target.isComputeDeferred=True
            for a,b in zip(contour,contour[1:]+contour[:1]):
                target.sketchCurves.sketchLines.addByTwoPoints(adsk.core.Point3D.create(a[0]/10,a[1]/10,0),adsk.core.Point3D.create(b[0]/10,b[1]/10,0))
            target.isComputeDeferred=False
        if old!=spec['matrix_cable_slot_mm']:
            assert old==[18.25,117.0,15,9],old
            curves=[]
            for c in sketch.sketchCurves:
                b=c.boundingBox
                if not c.isConstruction and b.minPoint.x>=.6249 and b.maxPoint.x<=2.5751 and b.minPoint.y>=11.1999 and b.maxPoint.y<=12.2501:curves.append(c)
            assert len(curves)>200,len(curves)
            sketch.isComputeDeferred=True
            for c in curves:c.deleteMe()
            outline(sketch)
            visibility=[(o,o.isLightBulbOn) for o in root.allOccurrences if o.component==base or o.component.name=='MODULAR_STACK_REFERENCE']
            for o,_ in visibility:o.isLightBulbOn=True
            for body in base.bRepBodies:body.isLightBulbOn=True
            # Restore a bounded patch containing only the old cable/clamp opening.
            # Direct-design bodies do not reliably recompute from edited sketches.
            patch=base.sketches.add(base.xYConstructionPlane);patch.name='RESTORE_MATRIX_SLOT_BEFORE_DOWN_0_5MM'
            patch.sketchCurves.sketchLines.addTwoPointRectangle(adsk.core.Point3D.create(.6,11.1,0),adsk.core.Point3D.create(2.6,12.3,0))
            assert patch.profiles.count==1,patch.profiles.count
            target=base.bRepBodies.item(0)
            feature=base.features.extrudeFeatures.addSimple(patch.profiles.item(0),adsk.core.ValueInput.createByReal(-.2),adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
            tools=adsk.core.ObjectCollection.create();tools.add(feature.bodies.item(0))
            join=base.features.combineFeatures.createInput(target,tools);join.operation=adsk.fusion.FeatureOperations.JoinFeatureOperation
            base.features.combineFeatures.add(join);patch.isVisible=False
            cut=base.sketches.add(base.xYConstructionPlane);cut.name='MATRIX_CABLE_SLOT_15x9_Y116_5'
            outline(cut);assert cut.profiles.count==1,cut.profiles.count
            inp=base.features.extrudeFeatures.createInput(cut.profiles.item(0),adsk.fusion.FeatureOperations.CutFeatureOperation)
            inp.setDistanceExtent(False,adsk.core.ValueInput.createByReal(-.2));inp.participantBodies=list(base.bRepBodies)
            base.features.extrudeFeatures.add(inp);cut.isVisible=False
            for o,v in visibility:o.isLightBulbOn=v
            marker.value=json.dumps(spec['matrix_cable_slot_mm'])
            base.attributes.add('TOERN','matrixCableSlot15x9',marker.value)
        # Verify the actual solid has the intended merged hole boundary.
        expected=[min(p[0] for p in contour),min(p[1] for p in contour),max(p[0] for p in contour),max(p[1] for p in contour)]
        checks=[]
        for body in base.bRepBodies:
            for face in body.faces:
                for loop in face.loops:
                    if loop.isOuter:continue
                    bounds=[min(e.boundingBox.minPoint.x for e in loop.edges)*10,min(e.boundingBox.minPoint.y for e in loop.edges)*10,max(e.boundingBox.maxPoint.x for e in loop.edges)*10,max(e.boundingBox.maxPoint.y for e in loop.edges)*10]
                    if max(abs(a-b) for a,b in zip(bounds,expected))<.002:checks.append(bounds)
        assert checks,expected
        manager=design.exportManager;assert manager.execute(manager.createFusionArchiveExportOptions(str(housing/'32_16/toern_default.f3d')))
        (Path(__file__).parent/'result.json').write_text(json.dumps({'document':app.activeDocument.name,'slot_center_mm':[x,y],'slot_size_mm':[w,h],'bounds_mm':[x-w/2,y-h/2,x+w/2,y+h/2],'downward_move_mm':.5,'merged_with_upper_left_clamp':True,'native_solid_hole_bounds_mm':checks,'base_solid_verified':True,'local_archive':'32_16/toern_default.f3d'},indent=2)+'\n')
        app.userInterface.messageBox('Matrix cable slot moved down 0.5 mm to (18.25,116.5); size 15 x 9 mm preserved. Native solid verified and local F3D saved.')
    except Exception:
        try:sketch.isComputeDeferred=False
        except Exception:pass
        (Path(__file__).parent/'error.txt').write_text(traceback.format_exc())
        app.userInterface.messageBox(traceback.format_exc())
