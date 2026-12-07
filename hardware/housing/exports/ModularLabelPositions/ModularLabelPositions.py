"""Centre actual Fusion glyphs on the panel layout targets and export them."""
import json
import traceback
from pathlib import Path

import adsk.core
import adsk.fusion


def run(context):
    app = adsk.core.Application.get()
    try:
        housing = Path(__file__).resolve().parents[2]
        targets = {t['text']: t for t in json.loads((housing / 'exports/ModularPanel/panel_spec.json').read_text())['labels']}
        design = adsk.fusion.Design.cast(app.activeProduct)
        sketch = next(s for s in design.rootComponent.sketches if s.name == 'modular')

        def glyphs(text):
            paths = []
            for curve in text.asCurves():
                evaluator = curve.evaluator
                ok, start, end = evaluator.getParameterExtents()
                assert ok
                ok, points = evaluator.getStrokes(start, end, .0001)
                assert ok
                paths.append([[p.x * 10, p.y * 10] for p in points])
            points = [p for path in paths for p in path]
            bounds = [min(p[0] for p in points), min(p[1] for p in points),
                      max(p[0] for p in points), max(p[1] for p in points)]
            return paths, bounds

        texts, checks = [], []
        for text in sketch.sketchTexts:
            target = targets[text.text]
            _, before = glyphs(text)
            dx = target['x'] - (before[0]+before[2])/2
            dy = target['y'] - (before[1]+before[3])/2
            was_fixed = text.isFixed
            text.isFixed = False
            entities = adsk.core.ObjectCollection.create()
            entities.add(text)
            transform = adsk.core.Matrix3D.create()
            transform.translation = adsk.core.Vector3D.create(dx/10,dy/10,0)
            assert sketch.move(entities,transform)
            text.isFixed = was_fixed
            paths, after = glyphs(text)
            center = [(after[0]+after[2])/2,(after[1]+after[3])/2]
            assert max(abs(a-b) for a,b in zip(center,[target['x'],target['y']])) < .002
            assert abs((after[2]-after[0])-(before[2]-before[0])) < .002
            assert abs((after[3]-after[1])-(before[3]-before[1])) < .002
            texts.append({'text': text.text, 'font': text.fontName, 'height_mm': text.height*10, 'style': int(text.textStyle), 'paths': paths})
            checks.append({'text': text.text, 'before_bounds_mm': before, 'after_bounds_mm': after,
                           'translation_mm': [dx,dy], 'target_center_mm': [target['x'],target['y']]})
        assert len(texts) == len(targets)
        source = housing.parents[1] / 'tools/board-explorer/source/modular-fusion-lettering.json'
        source.write_text(json.dumps({'document': app.activeDocument.name, 'sketch': sketch.name, 'texts': texts}, indent=2))
        manager = design.exportManager
        assert manager.execute(manager.createFusionArchiveExportOptions(str(housing / '32_16/toern_default.f3d')))
        (housing / 'exports/ModularLabelPositions/result.json').write_text(json.dumps({
            'document': app.activeDocument.name, 'checks': checks,
            'glyph_shapes_and_fonts_preserved': True, 'native_outline_export_updated': True,
            'local_archive': '32_16/toern_default.f3d',
        }, indent=2) + '\n')
        if not (isinstance(context,dict) and context.get('silent')):
            app.userInterface.messageBox('Re-centred all modular labels using actual glyph bounds; native outlines and local F3D saved.')
        return True
    except Exception:
        if isinstance(context,dict) and context.get('silent'):
            raise
        app.userInterface.messageBox(traceback.format_exc())
