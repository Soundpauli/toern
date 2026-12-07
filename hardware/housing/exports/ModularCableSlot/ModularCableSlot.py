"""Add the modular matrix cable passage and save the complete local archive."""
import json
import math
import traceback
from pathlib import Path

import adsk.core
import adsk.fusion


def run(context):
    app = adsk.core.Application.get()
    try:
        housing = Path(__file__).resolve().parents[2]
        spec = json.loads((housing / 'exports/ModularPanel/panel_spec.json').read_text())
        x, y, width, height = spec['matrix_cable_slot_mm']
        if spec.get('matrix_cable_slot_merges_clamp'):
            import importlib.util
            path = housing / 'exports/ModularCableSlotResize/ModularCableSlotResize.py'
            module_spec = importlib.util.spec_from_file_location('modular_cable_slot_resize',path)
            module = importlib.util.module_from_spec(module_spec)
            module_spec.loader.exec_module(module)
            module.run(context)
            return
        design = adsk.fusion.Design.cast(app.activeProduct)
        root = design.rootComponent

        def capsule(sketch):
            radius = height / 2
            offset = (width - height) / 2
            point = lambda a, b: adsk.core.Point3D.create(a / 10, b / 10, 0)
            for dy in (-radius, radius):
                sketch.sketchCurves.sketchLines.addByTwoPoints(point(x-offset, y+dy), point(x+offset, y+dy))
            for cx, dy in [(x+offset, -radius), (x-offset, radius)]:
                sketch.sketchCurves.sketchArcs.addByCenterStartSweep(point(cx, y), point(cx, y+dy), math.pi)

        sketch = next(s for s in root.sketches if s.name == 'modular')
        existing = sketch.attributes.itemByName('TOERN', 'matrixCableSlot')
        old_slot = json.loads(existing.value) if existing else None

        def move_slot(target):
            if not old_slot or old_slot == spec['matrix_cable_slot_mm']:
                return
            ox, oy, ow, oh = old_slot
            curves = adsk.core.ObjectCollection.create()
            for curve in target.sketchCurves:
                bounds = curve.boundingBox
                if (bounds.minPoint.x >= (ox-ow/2)/10-.0002 and bounds.maxPoint.x <= (ox+ow/2)/10+.0002
                    and bounds.minPoint.y >= (oy-oh/2)/10-.0002 and bounds.maxPoint.y <= (oy+oh/2)/10+.0002):
                    curves.add(curve)
            assert curves.count == 4, curves.count
            transform = adsk.core.Matrix3D.create()
            transform.translation = adsk.core.Vector3D.create((x-ox)/10,(y-oy)/10,0)
            target.move(curves,transform)

        move_slot(sketch)
        if existing:
            existing.value = json.dumps(spec['matrix_cable_slot_mm'])
        if not sketch.attributes.itemByName('TOERN', 'matrixCableSlot'):
            capsule(sketch)
            sketch.attributes.add('TOERN', 'matrixCableSlot', json.dumps(spec['matrix_cable_slot_mm']))
        base = next(o.component for o in root.allOccurrences if o.component.name == 'BASE_PANEL_REFERENCE_2mm')
        existing_cut = next((s for s in base.sketches if s.name == 'MATRIX_CABLE_SLOT_10x5'), None)
        if existing_cut:
            move_slot(existing_cut)
        if not base.attributes.itemByName('TOERN', 'matrixCableSlotCut'):
            visibility = [(o, o.isLightBulbOn) for o in root.allOccurrences
                          if o.component == base or o.component.name == 'MODULAR_STACK_REFERENCE']
            for occurrence, _ in visibility:
                occurrence.isLightBulbOn = True
            for body in base.bRepBodies:
                body.isLightBulbOn = True
            adsk.doEvents()
            cut = next((s for s in base.sketches if s.name == 'MATRIX_CABLE_SLOT_10x5'), None)
            if not cut:
                cut = base.sketches.add(base.xYConstructionPlane)
                cut.name = 'MATRIX_CABLE_SLOT_10x5'
                capsule(cut)
            assert cut.profiles.count == 1
            feature_input = base.features.extrudeFeatures.createInput(cut.profiles.item(0), adsk.fusion.FeatureOperations.CutFeatureOperation)
            feature_input.setDistanceExtent(False, adsk.core.ValueInput.createByReal(-.2))
            feature_input.participantBodies = list(base.bRepBodies)
            base.features.extrudeFeatures.add(feature_input)
            base.attributes.add('TOERN', 'matrixCableSlotCut', '10x5')
            cut.isVisible = False
            for occurrence, visible in visibility:
                occurrence.isLightBulbOn = visible
        manager = design.exportManager
        archive = housing / '32_16/toern_default.f3d'
        if not manager.execute(manager.createFusionArchiveExportOptions(str(archive))):
            raise RuntimeError('Fusion archive export failed')
        (housing / 'exports/ModularCableSlot/result.json').write_text(json.dumps({
            'document': app.activeDocument.name, 'slot_center_mm': [x,y],
            'slot_size_mm': [width,height], 'bounds_mm': [x-width/2,y-height/2,x+width/2,y+height/2],
            'root_sketch_updated': True, 'base_reference_body_cut': True,
            'local_archive': '32_16/toern_default.f3d',
        }, indent=2) + '\n')
        app.userInterface.messageBox('Added 10 × 5 mm matrix cable slot to modular sketch and base solid; local F3D saved.')
    except Exception:
        app.userInterface.messageBox(traceback.format_exc())
