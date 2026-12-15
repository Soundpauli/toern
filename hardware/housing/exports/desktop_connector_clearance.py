"""Manufacturing correction applied after the archived Fusion sketch export.

PJ392A three-pole panel sockets have an M8 neck. Legacy desktop cut circles
were 6.3 mm; use 8.5 mm, matching the modular panel. Native F3D archives retain
that older geometry, so every desktop exporter applies this explicit override.
"""
import math

NOTE = 'PJ392A M8 mounting holes: diameter 8.5 mm (legacy Fusion archive: 6.3 mm).'

def cut_curve(curve):
    if (curve['type'] == 'Circle3D' and not curve.get('fixed')
            and not curve.get('construction')
            and math.isclose(curve['radius'], 3.15, abs_tol=1e-5)):
        return {**curve, 'radius': 4.25}
    return curve
