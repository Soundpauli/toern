"""Replace the old bottom notch with a 4 x 4 mm right-edge notch beside DIN."""
import json,math,traceback
from pathlib import Path
import adsk.core
import adsk.fusion

def run(context):
    app=adsk.core.Application.get()
    try:
        housing=Path(__file__).resolve().parents[2]
        spec=json.loads((housing/'exports/ModularPanel/panel_spec.json').read_text());notch=spec['din_edge_notch_mm']
        y=notch['center_y'];r=notch['width']/2;depth=notch['depth'];cx=182.5-depth+r
        design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
        base=next(o.component for o in root.allOccurrences if o.component.name=='BASE_PANEL_REFERENCE_2mm')
        marker=base.attributes.itemByName('TOERN','dinEdgeNotch');old=json.loads(marker.value);assert old['edge'] in ['bottom','right']
        point=lambda x,y:adsk.core.Point3D.create(x/10,y/10,0)
        if old['edge']=='bottom':
            before=sum(b.volume for b in base.bRepBodies)
            for sketch in [next(s for s in root.sketches if s.name=='modular'),next(s for s in base.sketches if s.name=='BASE_PANEL_REFERENCE_2mm_profile')]:
                remove=[]
                for c in sketch.sketchCurves:
                    if c.isConstruction or c.isFixed:continue
                    b=c.boundingBox
                    bottom=abs(b.minPoint.y)<.0001 and abs(b.maxPoint.y)<.0001
                    old_notch=b.minPoint.x>=15.9999 and b.maxPoint.x<=16.3501 and b.minPoint.y>=-.0001 and b.maxPoint.y<=.6001
                    right=abs(b.minPoint.x-18.25)<.0001 and abs(b.maxPoint.x-18.25)<.0001 and b.maxPoint.y-b.minPoint.y>12
                    if bottom or old_notch or right:remove.append(c)
                assert len(remove)==6,(sketch.name,len(remove))
                sketch.isComputeDeferred=True
                for c in remove:c.deleteMe()
                for a,b in spec['cut_lines']:
                    if (a[1]==128.5 and b[1]==128.5) or (a[0]==0 and b[0]==0):continue
                    sketch.sketchCurves.sketchLines.addByTwoPoints(point(*a),point(*b))
                sketch.sketchCurves.sketchArcs.addByCenterStartSweep(point(cx,y),point(cx,y+r),math.pi)
                sketch.isComputeDeferred=False
            visibility=[(o,o.isLightBulbOn) for o in root.allOccurrences if o.component==base or o.component.name=='MODULAR_STACK_REFERENCE']
            for o,_ in visibility:o.isLightBulbOn=True
            for b in base.bRepBodies:b.isLightBulbOn=True
            patch=base.sketches.add(base.xYConstructionPlane);patch.name='CLOSE_OLD_DIN_BOTTOM_NOTCH'
            patch.sketchCurves.sketchLines.addTwoPointRectangle(point(159.5,0),point(164,6.5));assert patch.profiles.count==1
            body=base.bRepBodies.item(0);fill=base.features.extrudeFeatures.addSimple(patch.profiles.item(0),adsk.core.ValueInput.createByReal(-.2),adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
            tools=adsk.core.ObjectCollection.create();tools.add(fill.bodies.item(0));join=base.features.combineFeatures.createInput(body,tools);join.operation=adsk.fusion.FeatureOperations.JoinFeatureOperation;base.features.combineFeatures.add(join);patch.isVisible=False
            cut=base.sketches.add(base.xYConstructionPlane);cut.name='DIN_RIGHT_EDGE_NOTCH_4x4'
            for a,b in [((cx,y-r),(183.5,y-r)),((183.5,y-r),(183.5,y+r)),((183.5,y+r),(cx,y+r))]:cut.sketchCurves.sketchLines.addByTwoPoints(point(*a),point(*b))
            cut.sketchCurves.sketchArcs.addByCenterStartSweep(point(cx,y),point(cx,y+r),math.pi);assert cut.profiles.count==1
            inp=base.features.extrudeFeatures.createInput(cut.profiles.item(0),adsk.fusion.FeatureOperations.CutFeatureOperation);inp.setDistanceExtent(False,adsk.core.ValueInput.createByReal(-.2));inp.participantBodies=list(base.bRepBodies);base.features.extrudeFeatures.add(inp);cut.isVisible=False
            for o,v in visibility:o.isLightBulbOn=v
            after=sum(b.volume for b in base.bRepBodies)
            old_area=old['width']*(old['depth']-old['width']/2)+math.pi*(old['width']/2)**2/2
            new_area=2*r*(depth-r)+math.pi*r*r/2
            assert abs((after-before)-(old_area-new_area)*2/1000)<.00001,(after-before,old_area,new_area)
            marker.value=json.dumps(notch)
        rounded=[]
        for body in base.bRepBodies:
            for face in body.faces:
                c=adsk.core.Cylinder.cast(face.geometry)
                if c and math.hypot(c.origin.x-cx/10,c.origin.y-y/10)<.0001 and abs(c.radius-r/10)<.0001:rounded.append(c.radius*10)
        assert rounded,'Native rounded notch face not found'
        manager=design.exportManager;assert manager.execute(manager.createFusionArchiveExportOptions(str(housing/'32_16/toern_default.f3d')))
        (Path(__file__).parent/'result.json').write_text(json.dumps({'document':app.activeDocument.name,'notch_mm':notch,'old_bottom_notch_closed':True,'native_rounded_face_radii_mm':rounded,'native_solid_verified':True,'local_archive':'32_16/toern_default.f3d'},indent=2)+'\n')
        app.userInterface.messageBox('Moved notch to right edge at DIN centre Y20.5; 4 mm high x 4 mm deep with R2 inner end. Bottom notch closed. Native solid verified and local F3D saved.')
    except Exception:
        (Path(__file__).parent/'error.txt').write_text(traceback.format_exc())
        app.userInterface.messageBox(traceback.format_exc())
