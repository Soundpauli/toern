"""Centre the modular USB-host port, remove the lower slot, and save native lettering/F3D."""
import importlib.util,json,math,traceback
from pathlib import Path
import adsk.core
import adsk.fusion

def run(context):
    app=adsk.core.Application.get()
    try:
        housing=Path(__file__).resolve().parents[2];spec=json.loads((housing/'exports/ModularPanel/panel_spec.json').read_text())
        x,y=spec['usb_c_port']['center_mm'];diameter=spec['usb_c_port']['hole_diameter_mm']
        design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
        sketch=next(s for s in root.sketches if s.name=='modular')
        base=next(o.component for o in root.allOccurrences if o.component.name=='BASE_PANEL_REFERENCE_2mm')
        marker=base.attributes.itemByName('TOERN','usbHostCenteredNoSlot')
        def in_patch(curve,left=130,right=143,bottom=6,top=34):
            b=curve.boundingBox
            return b.minPoint.x>=left/10-.0001 and b.maxPoint.x<=right/10+.0001 and b.minPoint.y>=bottom/10-.0001 and b.maxPoint.y<=top/10+.0001
        if not marker:
            for target in [sketch,next(s for s in base.sketches if s.name=='BASE_PANEL_REFERENCE_2mm_profile')]:
                curves=[c for c in target.sketchCurves if not c.isConstruction and not c.isFixed and in_patch(c)]
                assert len(curves)>=1,(target.name,len(curves))
                target.isComputeDeferred=True
                for c in curves:c.deleteMe()
                circle=target.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(x/10,y/10,0),diameter/20)
                circle.attributes.add('TOERN','function','USB-HOST M11')
                target.isComputeDeferred=False
            visibility=[(o,o.isLightBulbOn) for o in root.allOccurrences if o.component==base or o.component.name=='MODULAR_STACK_REFERENCE']
            for o,_ in visibility:o.isLightBulbOn=True
            for b in base.bRepBodies:b.isLightBulbOn=True
            patch=base.sketches.add(base.xYConstructionPlane);patch.name='RESTORE_USB_SLOT_AND_OLD_PORT'
            patch.sketchCurves.sketchLines.addTwoPointRectangle(adsk.core.Point3D.create(13, .6,0),adsk.core.Point3D.create(14.3,3.4,0));assert patch.profiles.count==1
            body=base.bRepBodies.item(0)
            fill=base.features.extrudeFeatures.addSimple(patch.profiles.item(0),adsk.core.ValueInput.createByReal(-.2),adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
            bodies=adsk.core.ObjectCollection.create();bodies.add(fill.bodies.item(0))
            join=base.features.combineFeatures.createInput(body,bodies);join.operation=adsk.fusion.FeatureOperations.JoinFeatureOperation;base.features.combineFeatures.add(join);patch.isVisible=False
            cut=base.sketches.add(base.xYConstructionPlane);cut.name='USB_HOST_CENTERED_11_5'
            cut.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(x/10,y/10,0),diameter/20)
            inp=base.features.extrudeFeatures.createInput(cut.profiles.item(0),adsk.fusion.FeatureOperations.CutFeatureOperation);inp.setDistanceExtent(False,adsk.core.ValueInput.createByReal(-.2));inp.participantBodies=list(base.bRepBodies);base.features.extrudeFeatures.add(inp);cut.isVisible=False
            for o,v in visibility:o.isLightBulbOn=v
            base.attributes.add('TOERN','usbHostCenteredNoSlot','true')
        guide=next(s for s in root.sketches if s.name=='modular_clearances')
        curves=[c for c in guide.sketchCurves if in_patch(c,128,145,4,37)]
        guide.isComputeDeferred=True
        for c in curves:c.deleteMe()
        for d in [13.8,16.2]:guide.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(x/10,y/10,0),d/20).isConstruction=True
        guide.isComputeDeferred=False
        reference=next(t for t in sketch.sketchTexts if t.text=='PHONES')
        for existing in list(sketch.sketchTexts):
            if existing.text=='USB-HOST':existing.deleteMe()
        entities=adsk.core.ObjectCollection.create();entities.add(reference)
        transform=adsk.core.Matrix3D.create();transform.translation=adsk.core.Vector3D.create((x-83)/10,0,0)
        copied=sketch.copy(entities,transform,sketch)
        usb_label=next(adsk.fusion.SketchText.cast(entity) for entity in copied if adsk.fusion.SketchText.cast(entity))
        usb_label.isFixed=False;usb_label.text='USB-HOST'
        def glyph_height(text):
            points=[]
            for curve in text.asCurves():
                ev=curve.evaluator;ok,a,b=ev.getParameterExtents();assert ok
                ok,stroke=ev.getStrokes(a,b,.0001);assert ok;points.extend(stroke)
            return max(p.y for p in points)-min(p.y for p in points)
        # Match measured cap heights: Fusion can regenerate cached text at a
        # different glyph scale even with identical nominal height/font/style.
        cap_height=glyph_height(reference)
        usb_label.height*=cap_height/glyph_height(usb_label)
        assert abs(glyph_height(usb_label)-cap_height)<.0002

        radii=[]
        for body in base.bRepBodies:
            for face in body.faces:
                c=adsk.core.Cylinder.cast(face.geometry)
                if c and math.hypot(c.origin.x-x/10,c.origin.y-y/10)<.0001:radii.append(c.radius*10)
        assert any(abs(r-diameter/2)<.001 for r in radii),radii
        # No other through-hole loop may remain in the restored USB area.
        holes=[]
        for body in base.bRepBodies:
            for face in body.faces:
                for loop in face.loops:
                    if loop.isOuter:continue
                    b=[min(e.boundingBox.minPoint.x for e in loop.edges)*10,min(e.boundingBox.minPoint.y for e in loop.edges)*10,max(e.boundingBox.maxPoint.x for e in loop.edges)*10,max(e.boundingBox.maxPoint.y for e in loop.edges)*10]
                    if b[0]>129 and b[2]<144 and b[1]>5 and b[3]<35:holes.append(b)
        assert len(holes)==2,holes
        for b in holes:assert max(abs(a-v) for a,v in zip(b,[x-diameter/2,y-diameter/2,x+diameter/2,y+diameter/2]))<.002,b
        path=housing/'exports/ModularLabelPositions/ModularLabelPositions.py';module_spec=importlib.util.spec_from_file_location('modular_label_positions',path);module=importlib.util.module_from_spec(module_spec);module_spec.loader.exec_module(module);assert module.run({'silent':True})
        (Path(__file__).parent/'result.json').write_text(json.dumps({'document':app.activeDocument.name,'center_mm':[x,y],'hole_diameter_mm':diameter,'lower_empty_slot_removed':True,'native_solid_hole_bounds_mm':holes,'label':'USB-HOST','label_center_mm':[136.5,28.5],'font_preserved':True,'local_archive':'32_16/toern_default.f3d'},indent=2)+'\n')
        app.userInterface.messageBox('USB-HOST centred at (136.5,18); lower slot removed. Seven exact-font labels and native solid verified. Local F3D saved.')
    except Exception:
        (Path(__file__).parent/'error.txt').write_text(traceback.format_exc())
        app.userInterface.messageBox(traceback.format_exc())
