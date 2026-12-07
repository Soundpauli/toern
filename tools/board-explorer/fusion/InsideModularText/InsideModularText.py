"""Read the active Fusion modular sketch's actual glyph curves, without edits."""
import json
import traceback
from pathlib import Path

import adsk.core
import adsk.fusion


def run(context):
    app = adsk.core.Application.get()
    try:
        design = adsk.fusion.Design.cast(app.activeProduct)
        sketch = next(s for s in design.rootComponent.sketches if s.name == 'modular')
        texts = []
        for text in sketch.sketchTexts:
            paths = []
            for curve in text.asCurves():
                evaluator = curve.evaluator
                ok, start, end = evaluator.getParameterExtents()
                if not ok:
                    raise RuntimeError('Cannot read glyph parameters')
                ok, strokes = evaluator.getStrokes(start, end, .0001)
                if not ok:
                    raise RuntimeError('Cannot sample native glyph')
                paths.append([[p.x * 10, p.y * 10] for p in strokes])
            texts.append({'text': text.text, 'font': text.fontName,
                          'style': int(text.textStyle), 'paths': paths})
        output = Path(__file__).resolve().parents[2] / 'source/modular-fusion-lettering.json'
        output.parent.mkdir(exist_ok=True)
        output.write_text(json.dumps({'document': app.activeDocument.name,
                                     'sketch': sketch.name, 'texts': texts}, indent=2))
        app.userInterface.messageBox(f'Exported {len(texts)} native Fusion text outlines for inside.')
    except Exception:
        app.userInterface.messageBox(traceback.format_exc())
