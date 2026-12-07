# TŒRN revJ board explorer

Standalone Three.js explorer with the complete component catalog, 3D board, pin connections and inspector. `website/board-explorer/` contains the embedded version used immediately after **Open & Hackable.** on the homepage. The embedded model spans the website width. Its inspector is closed by default and opens as a section-height overlay using the chevron on the right; its component selector provides keyboard access. Color/module controls and the bottom selection/status strip are omitted from the website embed.

## Run and check

No dependency installation or build is needed: Three.js 0.180.0 and the required addons are vendored locally.

The core runtime files are directly under `vendor/three/`. Do not move them
back under a `build/` directory: that runtime location was missing from the
live deployment and caused the viewer's 404 / blank canvas.

```sh
npm start --prefix tools/board-explorer
npm run check --prefix tools/board-explorer
```

Open `http://127.0.0.1:3813/`. The carrier and encoder PCBs default to black; the Teensy defaults to hidden. White component labels and the Ghost board control are omitted. Four DuPPa modules and their RGB encoders are selectable. Their header stack height is estimated; shaft illumination colors are illustrative.

`build-housing.py` generates the assembled housing from the Fusion sketch export, including 0.2 mm engraving pockets for the viewer. The engraving floors and sidewalls use separate, non-overlapping geometry. Opaque acrylic occludes internal parts; the LED cover calculates diffused light and perspective fading explicitly.

The **Desktop / Modular · 36 HP** selector switches between the desktop enclosure and the modular assembly. Link directly to the modular view with `?layout=modular`. It uses the production `modular.dxf` and `modular_front.dxf`, the 32×16 matrix, and the five-point revJ PCB mounting pattern. The PCB underside faces the panel on 10 mm standoffs; components face into the case. The 3.2 mm matrix cover uses the desktop 9H04 SC acrylic material and diffuser shader, with a 0.29 mm emitter gap. Four M2.5×10 socket screws, 2 mm spacers, washers and rear nuts fasten the cover to the 2 mm base. Six PJ392A jacks occupy MIDI in/out, clock in/out, SC out and the spare below SC; the opening beside LINE-IN holds a CY M11 USB-C panel port; all six M8 jack bores are Ø8.5 mm. Desktop-only accessories are omitted. These explorer stack settings do not alter manufacturing CAD.

Run the read-only `fusion/InsideModularText` script in Fusion with the housing document active to refresh `source/modular-fusion-lettering.json`. This exports actual `SketchText.asCurves()` geometry, avoiding font substitution and DXF cap-height differences. Run `build-modular.py` with the housing CAD Python environment (`ezdxf`, `shapely`) after changing modular DXFs or refreshing native text. It exports cut profiles and filled engraving regions, preserving letter/logo counters, to `assets/housing-modular.json`. Sync the website copy afterward.

`laser-cut-finish.js` adds deterministic visual kerf clearances, slight edge waviness/taper, and trace sheet bow to the rendered plates. Connector contours and manufacturing CAD data stay unchanged. Cut-edge striations are filtered at screen resolution, and the LED cover stays planar.

`speaker-assembly.js` builds an original dimensioned CES-402414-28-L200 visualization from [Same Sky's mechanical drawing](https://www.sameskydevices.com/product/resource/ces-402414-28-l200.pdf) (2026-02-16). Its 40.5 × 24.9 × 16.3 mm enclosure sits on the PCB, left edge aligned to J11's right edge and front edge aligned to the SD-reader PCB edge. Red and black leads terminate at SPEAKER J10 pins 1 / 2 (ROUT+ / ROUT−), with selectable electrical peers and a separate Speaker layer control.

## Keep the website embed current

Edit the shared application here, then run:

```sh
python3 tools/board-explorer/scripts/sync-website.py
python3 tools/board-explorer/scripts/sync-website.py --check
```

The sync copies application files, models, data, licenses and the minimal Three.js runtime. It generates the embed HTML from the standalone entry point. Embedding styles and the homepage section behavior are maintained in `embed/`. The homepage integration is in `website/index.html`.

The embedded canvas uses Ctrl/Command + wheel for zoom so normal wheel input can scroll the website. The inspector overlays the model on both desktop and mobile; opening it does not resize the canvas. Escape closes it. Rendering pauses while the canvas is outside the visible area.

## Refresh the carrier snapshot

Run `python3 scripts/refresh-pcb.py` after changing the revJ PCB. It exports the current board with KiCad components, pads, soldermask, silkscreen and STEP substitution, then refreshes component/pin metadata from that same PCB snapshot. The PCB source is read-only. For unchanged footprints whose CAD model links were removed, it retains the existing viewer component meshes, without restoring source model files or PCB links. The GLB records the PCB hash and retained references; `board-data.json` records both PCB and GLB hashes. Then run `python3 scripts/sync-website.py`.

The module models come from `hardware/PCB/i2cencoder_v2_1/extra/upstream/Hardware/STEP/EncoderI2Cv21.step` and `RGB encoder.step`. The upstream module STEP does not include the local TC2030 ICSP change. Preserve `assets/encoder-NOTICE.txt` and `assets/encoder-LICENSE.txt` when redistributing. Three.js includes its MIT license in `vendor/three/LICENSE`.

## Netlify deployment

For `inside.toern.live`, publish the standalone entry point and runtime assets:

```sh
python3 tools/board-explorer/scripts/deploy-inside.py
```

Do not upload `website/board-explorer/` to this host: that directory is the marketing iframe embed. Its layout intentionally hides the catalog and gives the canvas the full frame. The standalone page uses a fixed-width catalog next to the canvas on desktop and Parts/Details sheets on mobile.

For the standalone tool, use a separate Netlify project with this folder as its publish directory and no build command. Do not publish this directory over the marketing site's root.

The marketing website target supplied for this task is `shiny-sherbet-23986f`. Once signed into an account with access, publish the complete existing `website/` directory to that project, including its existing functions and assets. The current CLI account could not access that project, so no production deployment was performed as part of this change.

The modular PHONES, LINE-OUT and LINE-IN positions include selectable 6.35 mm TRS socket visualizations with their own layer. Their black bodies, threaded barrels, washers, hex nuts and solder lugs follow the [Dunia product reference](https://www.dunia.com.bd/product/6-35mm-mic-socket-female-stereo-microphone-jack-panel-mount/). The listing gives only nominal 16 × 22 mm dimensions and an approximate 12 mm thread, not a mechanical drawing. Model proportions are illustrative; Ø12.5 mm fabrication holes allow clearance around the nominal 12 mm barrel; verify the purchased part before cutting.

The USB-C port beside LINE-IN, aligned with its centre uses the [CY CN-015-4P-HX supplier drawing](https://www.amazon.de/dp/B0DDPS9RV6?th=1): M11×1 thread, Ø13.8 mm bezel, 16.5 mm overall body, and 14 mm AF × 3 mm nut. Manufacturing files use an Ø11.5 mm opening at (136.5,18) mm. Its four-wire lead routes to a four-position JST-PH plug in J34.

Modular engraving labels are centred using actual Fusion glyph bounds rather than text frames. MIDI A / CLCK / SC centres share y=20.5 mm. The three audio labels are y=28.5 mm. DXFs and the viewer share native glyph curves, keeping font geometry, size, filled counters and placement consistent. `hardware/housing/exports/ModularLabelPositions` recentres the editable native texts and refreshes the outline snapshot and F3D.

The modular matrix cable slot is 15 × 9 mm at (18.25,118.0) mm, 1.5 mm above its former centre with X unchanged. It intentionally joins the upper-left base clamp slot; CAD and laser exports use one merged cut perimeter. The cover remains unchanged.

The selectable DIN layer models the [MEIRIYFA eight-pin panel socket](https://www.amazon.de/dp/B0CPS3NHKH): 31 × 26 mm flange, Ø23.6 mm rear body, 20 mm overall depth, keyed insert, female contacts and solder lugs. Production cuts are Ø24 mm plus Ø3.2 mm diagonal mounting holes on 24 × 19 mm centres. DIN pins 1–5 connect to J24 pins 1–5, and pins 6–8 to J13 pins 1–3, as requested. The audio jack metal uses a satin finish and flat nut edges at top and bottom.

The modular **Cables** layer adds matrix, USB-C, MIDI, clock, sidechain and DIN harnesses. The three 6.35 mm sockets remain unwired. Cable groups follow their connector layers and are selectable with their endpoint mappings. The spare lower SC jack has three loose leads. MIDI input sleeve stays unconnected; MIDI output sleeve is GND. MIDI extensions solder to the PCB jack pads on the panel-facing underside. Matrix J9 wiring passes around the PCB left edge and through the current cable opening. J24 is a 2.54 mm socket and gets a male pin header; J13/J25/J26/J27/J9 get JST-PH mating plugs. DIN custom mapping: 1=J24.1 GND, 2=J24.2 +5V, 3=J24.3 SDA, 4=J24.4 SCL, 5=J24.5 GPIO27, 6=J13.1 GPIO2, 7=J13.2 GPIO4, 8=J13.3 GPIO3. DIN spatial numbering follows the centre-6 convention illustrated in the [Lumberg KFV solder-side diagram](https://downloads.lumberg.com/datenblaetter/en/kfv.pdf); check the actual MEIRIYFA socket markings before soldering. Cable routing, lengths, insulation and plug shells are visual references, not a manufactured harness specification. CAD cutouts and the F3D are unchanged by this viewer wiring layer.

USB-HOST layout: one Ø11.5 mm opening at (136.5,18) mm, aligned with the audio socket centres. The former lower 11 x 12 mm slot is removed. USB-HOST lettering is centred at (136.5,28.5) mm and matches the native PHONES font, style and measured letter height. Viewer harness: J34.1=5V-HOST, J34.2=D−, J34.3=D+, J34.4=GND; both host selectors must select J34 (2–3).

DIN edge notch: 4 mm high x 4 mm deep, opening through the RIGHT panel edge at X=182.5 mm, centred at Y=20.5 mm to match DIN.MOD. Bounds X=178.5–182.5 mm, Y=18.5–22.5 mm; R2 rounded inner end. The former bottom notch is closed.
