import adsk.core, adsk.fusion, os, traceback, math

HOUSING = '/Users/jank/git/toern/hardware/housing'
MODULAR_DIR = os.path.join(HOUSING, 'exports', 'ModularPanel')
RAIL_CENTERS = [(x, y) for x in (7.5, 175.14) for y in (3.0, 125.5)]
OLD_MH4 = (14.62, 80.33)
NEW_MH4 = (24.42, 66.68)
REVJ_PCB_HOLES = [
    (99.07, 88.08),
    (51.72, 93.18),
    (147.82, 70.28),
    NEW_MH4,
    (68.07, 63.13),
]


def run(context):
    app = adsk.core.Application.get()
    ui = app.userInterface
    try:
        d = adsk.fusion.Design.cast(app.activeProduct)
        if not d:
            raise RuntimeError('No active Fusion design')
        root = d.rootComponent
        sk = next(s for s in root.sketches if s.name.lower() == 'modular')
        ref = next(s for s in root.sketches if s.name == 'modular_clearances')

        manager = d.exportManager
        backup = '/tmp/toern_before_usb_slot_update.f3d'
        if not os.path.exists(backup):
            if not manager.execute(manager.createFusionArchiveExportOptions(backup)):
                raise RuntimeError('Backup failed')

        def pt(x, y):
            return adsk.core.Point3D.create(x / 10.0, y / 10.0, 0.0)

        def add_circle(target, x, y, diam, construction=False):
            c = target.sketchCurves.sketchCircles.addByCenterRadius(pt(x, y), diam / 20.0)
            c.isConstruction = construction
            return c

        def add_capsule(target, x, y, w, h, construction=False):
            r = min(w, h) / 2.0
            dx = abs(w - h) / 2.0
            vertical = h > w

            def q(u, v):
                return pt(x - v, y + u) if vertical else pt(x + u, y + v)

            for v in (-r, r):
                ln = target.sketchCurves.sketchLines.addByTwoPoints(q(-dx, v), q(dx, v))
                ln.isConstruction = construction
            if vertical:
                a1 = target.sketchCurves.sketchArcs.addByCenterStartSweep(pt(x, y + dx), pt(x + r, y + dx), math.pi)
                a2 = target.sketchCurves.sketchArcs.addByCenterStartSweep(pt(x, y - dx), pt(x - r, y - dx), math.pi)
            else:
                a1 = target.sketchCurves.sketchArcs.addByCenterStartSweep(pt(x + dx, y), pt(x + dx, y - r), math.pi)
                a2 = target.sketchCurves.sketchArcs.addByCenterStartSweep(pt(x - dx, y), pt(x - dx, y + r), math.pi)
            a1.isConstruction = construction
            a2.isConstruction = construction

        # 1) Replace 5.5 x 3.2 mm rail slots with 5.5 x 3.4 mm rail slots
        has_new_rail = any(
            isinstance(c, adsk.fusion.SketchArc)
            and not c.isConstruction
            and abs(c.radius * 20.0 - 3.4) < 0.02
            and any(abs(c.centerSketchPoint.geometry.y * 10.0 - ry) < 0.05 for _, ry in RAIL_CENTERS)
            for c in sk.sketchCurves
        )
        if not has_new_rail:
            to_delete = []
            for c in list(sk.sketchCurves):
                if c.isConstruction or c.isFixed:
                    continue
                if isinstance(c, adsk.fusion.SketchArc):
                    p = c.centerSketchPoint.geometry
                    cx, cy = p.x * 10.0, p.y * 10.0
                    if abs(c.radius * 20.0 - 3.2) < 0.02 and any(abs(cx - rx) < 2.0 and abs(cy - ry) < 0.05 for rx, ry in RAIL_CENTERS):
                        to_delete.append(c)
                elif isinstance(c, adsk.fusion.SketchLine):
                    p0, p1 = c.startSketchPoint.geometry, c.endSketchPoint.geometry
                    x0, y0, x1, y1 = p0.x * 10.0, p0.y * 10.0, p1.x * 10.0, p1.y * 10.0
                    if abs(y0 - y1) < 0.01 and abs(abs(x0 - x1) - 2.3) < 0.05:
                        mx = (x0 + x1) / 2.0
                        if any(abs(mx - rx) < 0.05 and abs(abs(y0 - ry) - 1.6) < 0.05 for rx, ry in RAIL_CENTERS):
                            to_delete.append(c)
            for c in to_delete:
                c.deleteMe()
            for rx, ry in RAIL_CENTERS:
                add_capsule(sk, rx, ry, 5.5, 3.4, False)

        # 2) Move 11 x 12 mm vertical slot at x=136.5 from y=18.0 to y=13.0
        has_lowered_slot = any(
            isinstance(c, adsk.fusion.SketchArc)
            and not c.isConstruction
            and abs(c.centerSketchPoint.geometry.x * 10.0 - 136.5) < 0.05
            and abs(c.radius * 20.0 - 11.0) < 0.05
            and abs(c.centerSketchPoint.geometry.y * 10.0 - 13.0) < 1.0
            for c in sk.sketchCurves
        )
        if not has_lowered_slot:
            to_delete = []
            for c in list(sk.sketchCurves):
                if c.isConstruction or c.isFixed:
                    continue
                if isinstance(c, adsk.fusion.SketchArc):
                    p = c.centerSketchPoint.geometry
                    cx, cy = p.x * 10.0, p.y * 10.0
                    if abs(cx - 136.5) < 0.05 and abs(c.radius * 20.0 - 11.0) < 0.05 and abs(cy - 18.0) < 1.0:
                        to_delete.append(c)
                elif isinstance(c, adsk.fusion.SketchLine):
                    p0, p1 = c.startSketchPoint.geometry, c.endSketchPoint.geometry
                    x0, y0, x1, y1 = p0.x * 10.0, p0.y * 10.0, p1.x * 10.0, p1.y * 10.0
                    if abs(x0 - x1) < 0.01 and (abs(x0 - 131.0) < 0.05 or abs(x0 - 142.0) < 0.05):
                        my = (y0 + y1) / 2.0
                        if abs(my - 18.0) < 0.5 and abs(abs(y0 - y1) - 1.0) < 0.05:
                            to_delete.append(c)
            for c in to_delete:
                c.deleteMe()
            add_capsule(sk, 136.5, 13.0, 11.0, 12.0, False)

        # 3) Add Ø 11.5 mm round hole for M11x1.0 USB-C port at (136.5, 28.0)
        has_usb_hole = any(
            isinstance(c, adsk.fusion.SketchCircle)
            and not c.isConstruction
            and abs(c.centerSketchPoint.geometry.x * 10.0 - 136.5) < 0.05
            and abs(c.centerSketchPoint.geometry.y * 10.0 - 28.0) < 0.05
            and abs(c.radius * 20.0 - 11.5) < 0.05
            for c in sk.sketchCurves
        )
        if not has_usb_hole:
            add_circle(sk, 136.5, 28.0, 11.5, False)

        # 4) Move PCB MountingHole4 from revH (14.62, 80.33) to revJ (24.42, 66.68), keeping Ø 2.2 mm on panel
        has_new_mh4 = any(
            isinstance(c, adsk.fusion.SketchCircle)
            and not c.isConstruction
            and abs(c.centerSketchPoint.geometry.x * 10.0 - NEW_MH4[0]) < 0.05
            and abs(c.centerSketchPoint.geometry.y * 10.0 - NEW_MH4[1]) < 0.05
            and abs(c.radius * 20.0 - 2.2) < 0.05
            for c in sk.sketchCurves
        )
        if not has_new_mh4:
            for c in list(sk.sketchCurves):
                if isinstance(c, adsk.fusion.SketchCircle) and not c.isConstruction and not c.isFixed:
                    p = c.centerSketchPoint.geometry
                    if abs(p.x * 10.0 - OLD_MH4[0]) < 0.05 and abs(p.y * 10.0 - OLD_MH4[1]) < 0.05 and abs(c.radius * 20.0 - 2.2) < 0.05:
                        c.deleteMe()
            add_circle(sk, NEW_MH4[0], NEW_MH4[1], 2.2, False)

        # 5) Update modular_clearances reference sketch
        # 5a) Lower 14 x 15 mm slot clearance from y=18 to y=13
        to_delete_ref = []
        for c in list(ref.sketchCurves):
            if isinstance(c, adsk.fusion.SketchArc):
                p = c.centerSketchPoint.geometry
                cx, cy = p.x * 10.0, p.y * 10.0
                if abs(cx - 136.5) < 0.05 and abs(c.radius * 20.0 - 14.0) < 0.05 and abs(cy - 18.0) < 1.0:
                    to_delete_ref.append(c)
            elif isinstance(c, adsk.fusion.SketchLine):
                p0, p1 = c.startSketchPoint.geometry, c.endSketchPoint.geometry
                x0, y0, x1, y1 = p0.x * 10.0, p0.y * 10.0, p1.x * 10.0, p1.y * 10.0
                if abs(x0 - x1) < 0.01 and (abs(x0 - 129.5) < 0.05 or abs(x0 - 143.5) < 0.05):
                    my = (y0 + y1) / 2.0
                    if abs(my - 18.0) < 0.5 and abs(abs(y0 - y1) - 1.0) < 0.05:
                        to_delete_ref.append(c)
        if to_delete_ref:
            for c in to_delete_ref:
                c.deleteMe()
            add_capsule(ref, 136.5, 13.0, 14.0, 15.0, True)

        # 5b) Add USB-C bezel (13.8) + nut AC (16.2) circles
        for diam in (13.8, 16.2):
            exists = any(
                isinstance(c, adsk.fusion.SketchCircle)
                and abs(c.centerSketchPoint.geometry.x * 10.0 - 136.5) < 0.05
                and abs(c.centerSketchPoint.geometry.y * 10.0 - 28.0) < 0.05
                and abs(c.radius * 20.0 - diam) < 0.05
                for c in ref.sketchCurves
            )
            if not exists:
                add_circle(ref, 136.5, 28.0, diam, True)

        # 5c) Move MountingHole4 standoff clearance circle (Ø 5.0 mm) to revJ position
        has_new_mh4_ref = any(
            isinstance(c, adsk.fusion.SketchCircle)
            and abs(c.centerSketchPoint.geometry.x * 10.0 - NEW_MH4[0]) < 0.05
            and abs(c.centerSketchPoint.geometry.y * 10.0 - NEW_MH4[1]) < 0.05
            and abs(c.radius * 20.0 - 5.0) < 0.05
            for c in ref.sketchCurves
        )
        if not has_new_mh4_ref:
            for c in list(ref.sketchCurves):
                if isinstance(c, adsk.fusion.SketchCircle):
                    p = c.centerSketchPoint.geometry
                    if abs(p.x * 10.0 - OLD_MH4[0]) < 0.05 and abs(p.y * 10.0 - OLD_MH4[1]) < 0.05 and abs(c.radius * 20.0 - 5.0) < 0.05:
                        c.deleteMe()
            add_circle(ref, NEW_MH4[0], NEW_MH4[1], 5.0, True)

        # 6) Rebuild BASE_PANEL_REFERENCE_2mm and PCB_M2_STANDOFFS_REFERENCE_LENGTH_ASSUMED 3D bodies
        for co in d.allComponents:
            if co.name.startswith('BASE_PANEL_REFERENCE_2mm'):
                cs = co.sketches.add(co.xYConstructionPlane)
                cs.name = 'RevJ_USB_slot_updated_plate_profile'
                oldbodies = list(co.bRepBodies)
                cs.isComputeDeferred = True
                for c in sk.sketchCurves:
                    if c.isConstruction or c.isFixed:
                        continue
                    if isinstance(c, adsk.fusion.SketchCircle):
                        p = c.centerSketchPoint.geometry
                        add_circle(cs, p.x * 10.0, p.y * 10.0, c.radius * 20.0, False)
                    elif isinstance(c, adsk.fusion.SketchLine):
                        cs.sketchCurves.sketchLines.addByTwoPoints(c.startSketchPoint.geometry, c.endSketchPoint.geometry)
                    elif isinstance(c, adsk.fusion.SketchArc):
                        ev = c.geometry.evaluator
                        _, a, b = ev.getParameterExtents()
                        _, points = ev.getStrokes(a, b, 0.0001)
                        cs.sketchCurves.sketchArcs.addByThreePoints(points[0], points[len(points) // 2], points[-1])
                cs.isComputeDeferred = False
                profile = max(list(cs.profiles), key=lambda p: p.areaProperties().area)
                feature = co.features.extrudeFeatures.addSimple(
                    profile,
                    adsk.core.ValueInput.createByReal(-0.2),
                    adsk.fusion.FeatureOperations.NewBodyFeatureOperation,
                )
                body = feature.bodies.item(0)
                body.name = co.name
                body.opacity = 0.16
                for old in oldbodies:
                    old.deleteMe()
                cs.isVisible = False
            elif co.name.startswith('PCB_M2_STANDOFFS_REFERENCE_LENGTH_ASSUMED'):
                oldbodies = list(co.bRepBodies)
                if oldbodies:
                    bb = oldbodies[0].boundingBox
                    stand_h = bb.maxPoint.z - bb.minPoint.z
                    if stand_h <= 0:
                        stand_h = 1.9205
                else:
                    stand_h = 1.9205
                ps = co.sketches.add(co.xYConstructionPlane)
                ps.name = 'RevJ_standoffs_profile'
                ps.isComputeDeferred = True
                for hx, hy in REVJ_PCB_HOLES:
                    add_circle(ps, hx, hy, 4.0, False)
                    add_circle(ps, hx, hy, 2.2, False)
                ps.isComputeDeferred = False
                rings = [p for p in ps.profiles if p.profileLoops.count == 2]
                if len(rings) == 5:
                    for p in rings:
                        f = co.features.extrudeFeatures.addSimple(
                            p,
                            adsk.core.ValueInput.createByReal(stand_h),
                            adsk.fusion.FeatureOperations.NewBodyFeatureOperation,
                        )
                        f.bodies.item(0).opacity = 0.55
                    for old in oldbodies:
                        old.deleteMe()
                ps.isVisible = False

        # 7) Update 16_16 and 32_16 top-left wall USB cutout from single 14 x 6 mm (J4 only)
        #    to combined 27.61 x 6.00 mm (r=2.45 mm) covering both revJ USB-C ports (J33 + J4).
        USB_X0 = 41.68466714614424 - 13.610  # 28.07466714614424
        USB_X1 = 55.68466714614424
        USB_Y0 = -97.222205888128
        USB_Y1 = -91.22220588812797
        USB_R = 2.45

        def add_rounded_rect(target, x0, y0, x1, y1, r):
            xa0, xa1 = x0 + r, x1 - r
            ya0, ya1 = y0 + r, y1 - r
            lines = target.sketchCurves.sketchLines
            arcs = target.sketchCurves.sketchArcs
            lines.addByTwoPoints(pt(xa0, y1), pt(xa1, y1))
            lines.addByTwoPoints(pt(x1, ya1), pt(x1, ya0))
            lines.addByTwoPoints(pt(xa1, y0), pt(xa0, y0))
            lines.addByTwoPoints(pt(x0, ya0), pt(x0, ya1))
            arcs.addByCenterStartSweep(pt(xa0, ya1), pt(xa0, y1), math.pi / 2.0)
            arcs.addByCenterStartSweep(pt(xa0, ya0), pt(x0, ya0), math.pi / 2.0)
            arcs.addByCenterStartSweep(pt(xa1, ya0), pt(xa1, y0), math.pi / 2.0)
            arcs.addByCenterStartSweep(pt(xa1, ya1), pt(x1, ya1), math.pi / 2.0)

        for wall_sk in root.sketches:
            if wall_sk.name not in ('16_16', '32_16'):
                continue
            has_wide_usb = any(
                isinstance(c, adsk.fusion.SketchArc)
                and not c.isConstruction
                and abs(c.centerSketchPoint.geometry.x * 10.0 - (USB_X0 + USB_R)) < 0.05
                and abs(c.centerSketchPoint.geometry.y * 10.0 - (USB_Y1 - USB_R)) < 0.05
                and abs(c.radius * 10.0 - USB_R) < 0.05
                for c in wall_sk.sketchCurves
            )
            if not has_wide_usb:
                to_del = []
                for c in list(wall_sk.sketchCurves):
                    if c.isConstruction or c.isFixed:
                        continue
                    if isinstance(c, adsk.fusion.SketchLine):
                        p0, p1 = c.startSketchPoint.geometry, c.endSketchPoint.geometry
                        x0, y0, x1, y1 = p0.x * 10.0, p0.y * 10.0, p1.x * 10.0, p1.y * 10.0
                        if 41.0 <= min(x0, x1) <= 56.0 and 41.0 <= max(x0, x1) <= 56.0 and -98.0 <= min(y0, y1) <= -90.0 and -98.0 <= max(y0, y1) <= -90.0:
                            to_del.append(c)
                    elif isinstance(c, adsk.fusion.SketchArc):
                        p = c.centerSketchPoint.geometry
                        cx, cy = p.x * 10.0, p.y * 10.0
                        if 41.0 <= cx <= 56.0 and -98.0 <= cy <= -90.0 and abs(c.radius * 10.0 - USB_R) < 0.05:
                            to_del.append(c)
                for c in to_del:
                    c.deleteMe()
                add_rounded_rect(wall_sk, USB_X0, USB_Y0, USB_X1, USB_Y1, USB_R)

            # 7b) Update fixed icons (all 4 icons: HP, ARROW_OUT, MIC, ARROW_IN matched to h=5.040 mm
            #     and top/bottom aligned per part), 2/3-size HOST/POWER text, and 2.3 mm SD card slot.
            X_J33 = 35.07466714614424
            X_J4 = 48.68466714614424
            Y_TXT = -100.20

            ARROW_OUT_LINES = [
                ((72.00113, -94.56834), (73.08213, -95.64)),
                ((73.08213, -95.64), (75.76128, -92.9375)),
                ((75.76128, -92.9375), (76.93236, -94.09846)),
                ((76.93236, -94.09846), (77.00687, -90.6)),
                ((77.00687, -90.6), (73.50919, -90.70488)),
                ((73.50919, -90.70488), (74.68028, -91.86584)),
                ((74.68028, -91.86584), (72.00113, -94.56834)),
            ]
            ARROW_IN_LINES = [
                ((148.29838, -129.64777), (147.21906, -128.56216)),
                ((147.21906, -128.56216), (144.50503, -131.26047)),
                ((144.50503, -131.26047), (143.33576, -130.0844)),
                ((143.33576, -130.0844), (143.23534, -133.60216)),
                ((143.23534, -133.60216), (146.75363, -133.52216)),
                ((146.75363, -133.52216), (145.58436, -132.34608)),
                ((145.58436, -132.34608), (148.29838, -129.64777)),
            ]
            HP_LINES = [
                ((7.21776, -92.67529), (7.21776, -90.6)),
                ((7.21776, -90.6), (8.70011, -90.6)),
                ((8.70011, -90.6), (8.70011, -92.67529)),
                ((8.70011, -92.67529), (7.92928, -92.67529)),
                ((12.43564, -92.67529), (11.66481, -92.67529)),
                ((11.66481, -92.67529), (11.66481, -90.6)),
                ((11.66481, -90.6), (13.14717, -90.6)),
                ((13.14717, -90.6), (13.14717, -92.67529)),
            ]
            HP_ARCS = [
                (10.18246, -92.67529, 2.96471),
                (10.18246, -92.67529, 2.25318),
            ]

            # Remove any old/previous arrow_out, hp, arrow_in fixed curves and re-add exact aligned ones
            to_del_icons = []
            for c in list(wall_sk.sketchCurves):
                if c.isConstruction or not c.isFixed:
                    continue
                if isinstance(c, adsk.fusion.SketchLine):
                    p0, p1 = c.startSketchPoint.geometry, c.endSketchPoint.geometry
                    x0, y0, x1, y1 = p0.x * 10.0, p0.y * 10.0, p1.x * 10.0, p1.y * 10.0
                    xmin, xmax, ymin, ymax = min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1)
                    if (62.0 <= xmin and xmax <= 80.0 and -98.0 <= ymin and ymax <= -87.0):
                        to_del_icons.append(c)  # arrow_out (orig or rotated)
                    elif ((25.0 <= xmin and xmax <= 35.0 and -106.0 <= ymin and ymax <= -98.0)
                          or (xmin >= 5.0 and xmax <= 16.0 and -98.0 <= ymin and ymax <= -88.0)):
                        to_del_icons.append(c)  # headphones (orig or moved)
                    elif (140.0 <= xmin and xmax <= 152.0 and -136.0 <= ymin and ymax <= -127.0):
                        to_del_icons.append(c)  # arrow_in
                elif isinstance(c, adsk.fusion.SketchArc):
                    p = c.centerSketchPoint.geometry
                    cx, cy = p.x * 10.0, p.y * 10.0
                    if ((25.0 <= cx <= 35.0 and -106.0 <= cy <= -98.0)
                        or (5.0 <= cx <= 16.0 and -98.0 <= cy <= -88.0)):
                        to_del_icons.append(c)
            for c in to_del_icons:
                c.deleteMe()

            for (x0, y0), (x1, y1) in ARROW_OUT_LINES + ARROW_IN_LINES + HP_LINES:
                ln = wall_sk.sketchCurves.sketchLines.addByTwoPoints(pt(x0, y0), pt(x1, y1))
                ln.isFixed = True
            for cx, cy, rad in HP_ARCS:
                ac = wall_sk.sketchCurves.sketchArcs.addByCenterStartSweep(pt(cx, cy), pt(cx - rad, cy), math.pi)
                ac.isFixed = True

            # Replace HOST / POWER SketchTexts with 2/3-size (1.733 mm, 180-deg rotated)
            for t in list(wall_sk.sketchTexts):
                if t.text.strip().upper() in ('HOST', 'POWER'):
                    t.deleteMe()
            for label, tx_x in (('HOST', X_J33), ('POWER', X_J4)):
                ti = wall_sk.sketchTexts.createInput2(label, 0.26 * (2.0 / 3.0))
                ti.fontName = 'Space Grotesk'
                ti.textStyle = adsk.fusion.TextStyles.TextStyleBold
                ti.setAsMultiLine(
                    pt(tx_x - 5.5, Y_TXT - 1.5),
                    pt(tx_x + 5.5, Y_TXT + 1.5),
                    adsk.core.HorizontalAlignments.CenterHorizontalAlignment,
                    adsk.core.VerticalAlignments.MiddleVerticalAlignment,
                    0.0,
                )
                ti.isHorizontalFlip = True
                ti.isVerticalFlip = True
                wall_sk.sketchTexts.add(ti)

            # 7c) Enlarge SD card slot on mid-left (mic) wall from 2.1 mm -> 2.3 mm toward center (+Y)
            SD_X0, SD_X1 = 85.74410562627344, 101.74410562627344
            SD_Y0, SD_Y1 = -147.8933926718023, -145.5933926718023
            SD_R = 0.5
            to_del_sd = []
            for c in list(wall_sk.sketchCurves):
                if c.isConstruction or c.isFixed:
                    continue
                if isinstance(c, adsk.fusion.SketchLine):
                    p0, p1 = c.startSketchPoint.geometry, c.endSketchPoint.geometry
                    x0, y0, x1, y1 = p0.x * 10.0, p0.y * 10.0, p1.x * 10.0, p1.y * 10.0
                    if 85.0 <= min(x0, x1) and max(x0, x1) <= 102.5 and -148.5 <= min(y0, y1) and max(y0, y1) <= -145.0:
                        to_del_sd.append(c)
                elif isinstance(c, adsk.fusion.SketchArc):
                    p = c.centerSketchPoint.geometry
                    cx, cy = p.x * 10.0, p.y * 10.0
                    if 85.0 <= cx <= 102.5 and -148.5 <= cy <= -145.0:
                        to_del_sd.append(c)
            if to_del_sd:
                for c in to_del_sd:
                    c.deleteMe()
                add_rounded_rect(wall_sk, SD_X0, SD_Y0, SD_X1, SD_Y1, SD_R)

        d.computeAll()
        adsk.doEvents()

        for s in root.sketches:
            s.isVisible = s.name in ('modular', 'modular_clearances')
        cam = app.activeViewport.camera
        cam.isPerspective = False
        cam.eye = adsk.core.Point3D.create(9.125, 6.425, 60)
        cam.target = adsk.core.Point3D.create(9.125, 6.425, 0)
        cam.upVector = adsk.core.Vector3D.create(0, 1, 0)
        cam.isFitView = True
        app.activeViewport.camera = cam
        adsk.doEvents()
        app.activeViewport.refresh()
        adsk.doEvents()
        app.activeViewport.saveAsImageFile(os.path.join(HOUSING,'modular','modular_pcb.png'), 1800, 1300)

        if not manager.execute(manager.createFusionArchiveExportOptions(os.path.join(HOUSING,'32_16','toern_default.f3d'))):
            raise RuntimeError('Archive export failed')

        ui.messageBox(
            'Updated Fusion model:\n'
            '- Modular: 4x rail slots 5.5 x 3.4 mm, 11 x 12 mm slot at (136.5, 13.0), Ø 11.5 mm USB-C M11 hole at (136.5, 28.0), revJ MountingHole4 at (24.42, 66.68)\n'
            '- 16_16 & 32_16 top-left wall: 27.61 x 6.00 mm USB-C slot, aligned 5.04 mm HP + arrow, 2/3-size HOST/POWER\n'
            '- 16_16 & 32_16 mid-left wall: aligned 5.04 mm mic + arrow, SD card slot 16.0 x 2.3 mm (+0.2 mm toward center)\n\n'
            'Exported 32_16/toern_default.f3d & modular/modular_pcb.png. Press Cmd+S to save cloud version.'
        )
    except Exception:
        with open(os.path.join(MODULAR_DIR, 'usb_slot_error.txt'), 'w') as f:
            f.write(traceback.format_exc())
        ui.messageBox(traceback.format_exc())
