"""Generate and validate the 365 × 285 mm Desktop 32×16 shipping insert."""

from dataclasses import dataclass
from itertools import combinations
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

import ezdxf
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from shapely import affinity
from shapely.geometry import Point, Polygon, box

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
WIDTH, HEIGHT = 365, 285
SVG_UNITS_PER_MM = 4
SVG_STROKE_MM = 2
SHEET = box(0, 0, WIDTH, HEIGHT)
CENTRE_RAIL = box(184, 5, 188, 280)
CABLE_WIDTH = 10
ARCHIVE = HERE / "TOERN_32x16_Kartoneinlagen_365x285.zip"
PREVIEW = HERE / "Packplan.png"


@dataclass(frozen=True)
class Pocket:
    label: str
    body: Polygon
    channel: Polygon | None = None

    @property
    def cut(self):
        return self.body if self.channel is None else self.body.union(self.channel)


def rect(x, y, width, height):
    return box(x, y, x + width, y + height)


def pocket(label, x, y, width, height):
    return Pocket(label, rect(x, y, width, height))


def round_pocket(label, x, y, diameter):
    return Pocket(label, Point(x, y).buffer(diameter / 2, quad_segs=12))


def wire_slot(x, y, length, *, vertical=False):
    if vertical:
        return rect(x, y, CABLE_WIDTH, length)
    return rect(x, y, length, CABLE_WIDTH)


def plate_pockets():
    source = REPO / "tools/board-explorer/assets/housing-32_16.json"
    plates = {p["id"]: p for p in json.loads(source.read_text())["plates"]}
    placement = [
        ("32_16_5", "Linke Wand", 8, 13, 0),
        ("COMMON_1", "Bedienfeld", 8, 54.5, 90),
        ("COMMON_2", "Schräge Blende", 8, 137, 0),
        ("32_16_2", "LED-Abdeckung", 8, 163.5, 90),
        ("COMMON_3", "Frontwand", 8, 258.5, 0),
        ("32_16_1", "Bodenplatte", 184.5, 13, 0),
        ("32_16_4", "Rechte Wand", 184.5, 191, 0),
        ("32_16_3", "Rückwand", 184.5, 233, 0),
    ]
    assert {ref for ref, *_ in placement} == set(plates)
    for ref, name, x, y, angle in placement:
        # Viewer XY becomes top-down pack-plan XY by reflecting the CAD face.
        original = Polygon(plates[ref]["outer"])
        profile = affinity.scale(original, yfact=-1, origin=(0, 0))
        profile = affinity.rotate(profile, angle, origin=(0, 0))
        opening = profile.buffer(1.2).simplify(.08, preserve_topology=True)
        assert opening.covers(profile.buffer(1.1))
        left, top, *_ = opening.bounds
        yield Pocket(name, affinity.translate(opening, x - left, y - top))


def layout():
    return [
        ("01_Gehaeuse", "01  Gehäuseteile", 4, list(plate_pockets())),
        ("02_Platinen_Zubehoer", "02  Platinen und Zubehör", 36, [
            pocket("Carrier revJ", 10, 15, 172, 81),
            pocket("Teensy 4.1", 205, 15, 72, 23),
            pocket("Stiftleiste 1", 205, 50, 64, 13),
            pocket("Stiftleiste 2", 281, 50, 64, 13),
            pocket("4× Buchsenleisten", 205, 77, 68, 31),
            pocket("microSD", 205, 132, 28, 24),
            pocket("PSRAM 2×", 252, 132, 34, 24),
            *[pocket(f"ENC {n}", x, 119, 28, 28)
              for n, x in enumerate((14, 54, 94, 134), 1)],
            pocket("Touch-Inlay", 15, 172, 150, 30),
            pocket("4× Füße\n40 × 40 mm", 293, 75, 40, 40),
            *[round_pocket("", x, 193, 25) for x in (215, 255, 295, 335)],
        ]),
        ("03_Matrix_Audio_Touch", "03  Matrix, Audio und Touch", 20, [
            Pocket("LED-Matrix 32×16", rect(15, 183, 162, 82.4),
                   wire_slot(16, 61, 124, vertical=True)),
            Pocket("SPK1  ·  J10", rect(145, 12, 28, 44),
                   wire_slot(146, 55, 120, vertical=True)),
            pocket("J25–J27 mit Leitungen\n101 × 70 mm", 36, 70, 101, 70),
            pocket("PJ2", 39, 19, 23, 13),
            pocket("Moosgummi", 195, 17, 160, 81),
            pocket("T1–T5 mit Kabelbaum und J13\n160 × 157 mm", 195, 111, 160, 157),
        ]),
    ]


def rails(heights):
    """Two side rails, two end rails and one centre rail per height."""
    y = 3
    pieces = []
    for height in heights:
        for length in (363, 363, 275, 275, 275):
            pieces.append(rect((WIDTH - length) / 2, y, length, height))
            y += height + 2
    return pieces


def check_pockets(levels):
    for number, (name, _, _, pockets) in enumerate(levels, 1):
        for p in pockets:
            assert p.cut.geom_type == "Polygon" and p.cut.is_valid
            assert not p.cut.interiors, f"{p.label} would leave a loose island"
            assert SHEET.boundary.distance(p.cut) >= 8 - 1e-8 and SHEET.contains(p.cut), p.label
            if number > 1:
                assert not p.cut.intersects(CENTRE_RAIL), p.label
        minimum_web = min(a.cut.distance(b.cut) for a, b in combinations(pockets, 2))
        assert minimum_web >= 8 - 1e-8, f"{name}: web of {minimum_web:.2f} mm"
        print(f"{name}: {len(pockets)} pockets, minimum web {minimum_web:.1f} mm")


def outline(poly):
    return [(round(x, 3), round(y, 3)) for x, y in list(poly.exterior.coords)[:-1]]


def write_cut(directory, name, cuts, *, has_outline):
    doc = ezdxf.new("R2010")
    doc.units = 4
    doc.header["$MEASUREMENT"] = 1
    doc.header["$LIMMIN"] = (0, 0)
    doc.header["$LIMMAX"] = (WIDTH, HEIGHT)
    msp = doc.modelspace()
    doc.layers.new("SCHNITT", dxfattribs={"color": 7})
    svg_paths = []
    svg_stroke = SVG_STROKE_MM * SVG_UNITS_PER_MM
    for index, cut in enumerate(cuts):
        assert SHEET.covers(cut) and cut.is_valid
        points = outline(cut)
        dxf_points = [(x, round(HEIGHT - y, 3)) for x, y in points]
        msp.add_lwpolyline(dxf_points, close=True, dxfattribs={"layer": "SCHNITT"})
        d = " L ".join(f"{x * SVG_UNITS_PER_MM:.3f} {y * SVG_UNITS_PER_MM:.3f}"
                       for x, y in points)
        # Half of the perimeter stroke sits outside the SVG viewport.
        at_edge = has_outline and index == len(cuts) - 1
        stroke_override = f' stroke-width="{2 * svg_stroke}"' if at_edge else ""
        svg_paths.append(f'  <path d="M {d} Z"{stroke_override}/>')
    doc.set_modelspace_vport(height=310, center=(WIDTH / 2, HEIGHT / 2))
    target = directory / f"{name}.dxf"
    doc.saveas(target)
    reloaded = ezdxf.readfile(target)
    audit = reloaded.audit()
    assert reloaded.units == 4 and not audit.errors and not audit.fixes
    entities = list(reloaded.modelspace())
    assert len(entities) == len(cuts)
    for entity, nominal in zip(entities, cuts):
        assert entity.dxftype() == "LWPOLYLINE" and entity.closed
        assert entity.dxf.layer == "SCHNITT"
        poly = Polygon([(x, HEIGHT - y) for x, y in entity.get_points("xy")])
        assert poly.is_valid and poly.hausdorff_distance(nominal) < .001
    insets = cuts[:-1] if has_outline else cuts
    assert len({tuple(outline(c)) for c in cuts}) == len(cuts)
    assert all(a.disjoint(b) for a, b in combinations(insets, 2))
    if has_outline:
        assert cuts[-1].equals(SHEET)
    (directory / f"{name}.svg").write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}mm" height="{HEIGHT}mm"'
        f' viewBox="0 0 {WIDTH * SVG_UNITS_PER_MM} {HEIGHT * SVG_UNITS_PER_MM}">\n'
        f'<g fill="none" stroke="#000000" stroke-width="{svg_stroke}">\n'
        + "\n".join(svg_paths) + "\n</g>\n</svg>\n"
    )


def fill(ax, shape, **style):
    for part in shape.geoms if shape.geom_type == "MultiPolygon" else [shape]:
        ax.fill(*part.exterior.xy, **style)


def preview_stack(ax, levels, ink, cardboard):
    ax.set_title("Stapel im Querschnitt", loc="left", fontsize=13.2, color=ink,
                 weight="bold", pad=10)
    closed = ["Decklage", "Zwischenboden", "Zwischenboden", "Boden"]
    y = 0
    for index, (_, title, height, _) in enumerate(reversed(levels)):
        fill(ax, rect(0, y, 143, 4), color=cardboard)
        ax.text(156, y + 2, closed[index], fontsize=7.1, va="center", color=ink)
        y += 4
        fill(ax, rect(0, y, 143, height), color="#dce8df", edgecolor="#87684d",
             linewidth=.7)
        mask_y = y + height - (8 if height > 4 else 4)
        ax.plot((0, 143), (mask_y + 2, mask_y + 2), color="#87684d", linewidth=.9)
        ax.text(156, y + height / 2, f"{title}  ·  {height} mm",
                fontsize=7.2, va="center", color=ink)
        y += height
    fill(ax, rect(0, y, 143, 4), color=cardboard)
    ax.text(156, y + 2, closed[-1], fontsize=7.1, va="center", color=ink)
    ax.text(0, y + 12, f"3 Lochmasken und 2 Zwischenböden  ·  ca. {y + 4} mm mit Boden und Decklage",
            fontsize=7.5, va="center", color=ink)
    ax.set(xlim=(0, WIDTH), ylim=(y + 17, 0))
    ax.axis("off")


def preview(levels):
    ink, cardboard, paper, cable = "#262b27", "#e7d4b8", "#f7f4ed", "#b4d7cc"
    fig, panels = plt.subplots(2, 2, figsize=(13.2, 11.2), facecolor=paper)
    fig.subplots_adjust(left=.057, right=.943, top=.851, bottom=.08, wspace=.12, hspace=.23)
    fig.text(.057, .954, "TŒRN 32×16   /   KARTONEINLAGEN", fontsize=25,
             weight="bold", color=ink)
    fig.text(.058, .919, "365 × 285 mm  ·  Karton ca. 4 mm  ·  Packreihenfolge von unten nach oben",
             fontsize=12, color="#515b52")
    fig.text(.058, .893, "Türkis markiert die 10 mm breiten Kabelkanäle. Die gestrichelte Linie zeigt den Mittelsteg.",
             fontsize=10, color="#3c685a")
    for number, (ax, (_, title, height, pockets)) in enumerate(zip(panels.flat, levels), 1):
        ax.set_title(title, loc="left", fontsize=13.2, color=ink, weight="bold", pad=10)
        ax.text(WIDTH, -10.5, f"{height} mm Fachhöhe", ha="right", va="center",
                fontsize=8.0, color="#515b52")
        fill(ax, SHEET, color=cardboard, edgecolor="#87684d", linewidth=.9)
        if number > 1:
            ax.plot((186, 186), (5, 280), color="#87684d", linewidth=.8, dashes=(4, 4))
        for p in pockets:
            fill(ax, p.cut, color=paper, edgecolor="#8c7358", linewidth=.75)
            if p.channel is not None:
                fill(ax, p.channel.difference(p.body), color=cable, linewidth=0)
            if p.label:
                center = p.body.representative_point()
                width = p.body.bounds[2] - p.body.bounds[0]
                label_length = max(map(len, p.label.splitlines()))
                label_size = min(7.1, max(4.8, 1.4 * width / label_length))
                ax.text(center.x, center.y, p.label, fontsize=label_size,
                        ha="center", va="center", color=ink)
        if number == 2:
            ax.text(275, 216, "4× Knöpfe", fontsize=7.1, ha="center", va="center", color=ink)
        ax.set(xlim=(0, WIDTH), ylim=(HEIGHT, 0), aspect="equal")
        ax.axis("off")
    preview_stack(panels.flat[-1], levels, ink, cardboard)
    fig.text(.058, .041, "Boden → 01 → Zwischenboden → 02 → Zwischenboden → 03 → Decklage",
             fontsize=10, color=ink)
    fig.savefig(PREVIEW, dpi=170)
    plt.close(fig)


def add_to_zip(archive, file, name):
    info = ZipInfo(name, date_time=(2026, 12, 15, 0, 0, 0))
    archive.writestr(info, file.read_bytes(), compress_type=ZIP_DEFLATED)


def main():
    ezdxf.options.write_fixed_meta_data_for_testing = True
    levels = layout()
    check_pockets(levels)
    preview(levels)
    with TemporaryDirectory() as work:
        directory = Path(work)
        for name, _, _, pockets in levels:
            write_cut(directory, name, [*(p.cut for p in pockets), SHEET], has_outline=True)
        write_cut(directory, "00_Zwischenboden_Boden_Decklage", [SHEET], has_outline=True)
        write_cut(directory, "04_Stege_4_4_12_28", rails([4, 4, 12, 28]), has_outline=False)
        with ZipFile(ARCHIVE, "w") as archive:
            for file in sorted(directory.iterdir()):
                add_to_zip(archive, file, f"{file.suffix[1:].upper()}/{file.name}")
            add_to_zip(archive, HERE / "README.md", "Packanleitung.md")
            add_to_zip(archive, PREVIEW, PREVIEW.name)
    with ZipFile(ARCHIVE) as archive:
        assert archive.testzip() is None


if __name__ == "__main__":
    main()
