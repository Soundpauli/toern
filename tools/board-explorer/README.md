# TŒRN revJ board explorer

Standalone Three.js explorer with the complete component catalog, 3D board, pin connections and inspector. `website/board-explorer/` contains the embedded version used immediately after **Open & Hackable.** on the homepage. The embedded model spans the website width. Its inspector is closed by default and opens as a section-height overlay using the chevron on the right; its component selector provides keyboard access. The website embed starts with the complete housing, matrix, knobs and accessories visible, matching the standalone layouts. The bottom selection/status strip is omitted.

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

The marketing website is Netlify project `shiny-sherbet-23986f` (`105afde4-cfa5-4d76-b3a6-269f6726fac4`), serving `https://toern.live`. Use the account `jpkuntoff+ni404@gmail.com`. On 8 December 2026, the homepage and current viewer were published as deploy `6b18367fbdf42a2bf96e4e97` after draft validation. The deployment preserved all existing production paths and changed only `index.html` and `board-explorer/`. That production baseline had no deployed functions; do not bundle the local macOS ffmpeg binary into a Linux function when making a frontend-only deployment.

The modular PHONES, LINE-OUT and LINE-IN positions include selectable 6.35 mm TRS socket visualizations with their own layer. Their black bodies, threaded barrels, washers, hex nuts and solder lugs follow the [Dunia product reference](https://www.dunia.com.bd/product/6-35mm-mic-socket-female-stereo-microphone-jack-panel-mount/). The listing gives only nominal 16 × 22 mm dimensions and an approximate 12 mm thread, not a mechanical drawing. Model proportions are illustrative; Ø12.5 mm fabrication holes allow clearance around the nominal 12 mm barrel; verify the purchased part before cutting.

The USB-C port beside LINE-IN, aligned with its centre uses the [CY CN-015-4P-HX supplier drawing](https://www.amazon.de/dp/B0DDPS9RV6?th=1): M11×1 thread, Ø13.8 mm bezel, 16.5 mm overall body, and 14 mm AF × 3 mm nut. Manufacturing files use an Ø11.5 mm opening at (136.5,18) mm. Its four-wire lead routes to a four-position JST-PH plug in J34.

Modular engraving labels are centred using actual Fusion glyph bounds rather than text frames. MIDI A / CLCK / SC centres share y=20.5 mm. The three audio labels are y=28.5 mm. DXFs and the viewer share native glyph curves, keeping font geometry, size, filled counters and placement consistent. `hardware/housing/exports/ModularLabelPositions` recentres the editable native texts and refreshes the outline snapshot and F3D.

The modular matrix cable slot is 15 × 9 mm at (18.25,118.0) mm, 1.5 mm above its former centre with X unchanged. It intentionally joins the upper-left base clamp slot; CAD and laser exports use one merged cut perimeter. The cover remains unchanged.

The selectable DIN layer models the [MEIRIYFA eight-pin panel socket](https://www.amazon.de/dp/B0CPS3NHKH): 31 × 26 mm flange, Ø23.6 mm rear body, 20 mm overall depth, keyed insert, female contacts and solder lugs. Production cuts are Ø24 mm plus Ø3.2 mm diagonal mounting holes on 24 × 19 mm centres. DIN pins 1–5 connect to J24 pins 1–5, and pins 6–8 to J13 pins 1–3, as requested. The audio jack metal uses a satin finish and flat nut edges at top and bottom.

The modular **Cables** layer adds matrix, USB-C, MIDI, clock, sidechain and DIN harnesses. The three 6.35 mm sockets remain unwired. Cable groups follow their connector layers and are selectable with their endpoint mappings. The spare lower SC jack has three loose leads. MIDI input sleeve stays unconnected; MIDI output sleeve is GND. MIDI extensions solder to the PCB jack pads on the panel-facing underside. Matrix J9 wiring passes around the PCB left edge and through the current cable opening. J24 is a 2.54 mm socket and gets a male pin header; J13/J25/J26/J27/J9 get JST-PH mating plugs. DIN custom mapping: 1=J24.1 GND, 2=J24.2 +5V, 3=J24.3 SDA, 4=J24.4 SCL, 5=J24.5 GPIO27, 6=J13.1 GPIO2, 7=J13.2 GPIO4, 8=J13.3 GPIO3. DIN spatial numbering follows the centre-6 convention illustrated in the [Lumberg KFV solder-side diagram](https://downloads.lumberg.com/datenblaetter/en/kfv.pdf); check the actual MEIRIYFA socket markings before soldering. Cable routing, lengths, insulation and plug shells are visual references, not a manufactured harness specification. CAD cutouts and the F3D are unchanged by this viewer wiring layer.

USB-HOST layout: one Ø11.5 mm opening at (136.5,18) mm, aligned with the audio socket centres. The former lower 11 x 12 mm slot is removed. USB-HOST lettering is centred at (136.5,28.5) mm and matches the native PHONES font, style and measured letter height. Viewer harness: J34.1=5V-HOST, J34.2=D−, J34.3=D+, J34.4=GND; both host selectors must select J34 (2–3).

DIN edge notch: 4 mm high x 4 mm deep, opening through the RIGHT panel edge at X=182.5 mm, centred at Y=20.5 mm to match DIN.MOD. Bounds X=178.5–182.5 mm, Y=18.5–22.5 mm; R2 rounded inner end. The former bottom notch is closed.


## Minimal-height model

Choose **Minimal PCB** or open `?layout=minimal`. This is a separate mechanical visualization; the revJ PCB, manufacturing files and desktop/modular assemblies remain unchanged. The Teensy retains its desktop orientation, soldered directly with short pins and no sockets. Its underside clears existing carrier parts by 0.3 mm; its PCB bottom is at 4.404 mm above the carrier underside. Pogo contacts compress to match. Four bare RGB encoders sit directly on the main PCB, without DuPPa boards, header pins or sockets. Six generic three-pin 3.5 mm through-hole jacks replace the audio and MIDI jack models. The speaker, J10, U13 and its dedicated support parts, U17/C40/C41, C6 and S1 are omitted.

Heights from the carrier PCB underside: encoder mounting plane 1.6 mm, Teensy top 8.713 mm, jack bodies 7.2 mm, encoder body tops 9.6 mm and encoder shaft tips 26.900 mm. Encoder lead tips reach −2.058 mm, yielding 28.958 mm overall. The stack from lead tips to the tallest body (excluding encoder bushing/shaft) is 11.658 mm. Generic jack bodies measure 6 × 12 × 5.6 mm above the PCB. Measurements exclude knobs and enclosure. U1 is shifted 0.4 mm in the model to clear encoder 2. Original carrier copper remains visible as a reference; no electrical redesign is implied.


The minimal view includes the 32×16 LED matrix in front of the PCB, expanding the enclosure to 170 × 170 × 17 mm. It uses two formed black anodized aluminium sheet parts: a top/side U-shell and a base/end tray. Sheet thickness and inside bend radius are both 1.5 mm; all four 90° bends have actual curved geometry. The top has four Ø9.3 mm encoder bores and a 160.4 × 80.8 mm matrix window. A flush 3.2 mm PLEXIGLAS LED Black & White II 9H04 SC cover sits 0.4 mm above the LED tops. Its satin opaque surface hides the raw matrix and transmits the LED pattern with the desktop diffuser shader. Small folded supports hold the matrix near the deck; its three-wire harness reaches J9. Connector access windows remain on the sides and rear. Four knobs sit 2.1 mm above the top, giving approximately 36.1 mm overall height including feet. Housing, Knobs and LED matrix controls toggle these separately. The formed-part layout, corner reliefs and mounting tabs are visual concepts; no flat pattern, bend allowance, Fusion file or manufacturing export is produced.


Minimal touch layout: Touch 1/2/4/5 sit at the four encoder X positions, on the top deck at Z=35 mm, above the encoder row. Touch 3 sits at the upper-right rear edge (X=184, Y=5.5, Z=−69.5 mm), facing out of the rear wall. All five reuse the desktop Ø9.5 mm stud profile, with insulating collars and Ø6.2 mm panel openings. The Touch buttons layer toggles the set. The left of the front fascia carries a 7.5 mm high TŒRN wordmark in 0.15 mm deep filled engraving pockets. `assets/minimal-logo.json` preserves the native Fusion logo outlines and counters from the existing COMMON_1 artwork. These model changes leave the 170 × 170 × 17 mm shell and 36.1 mm height including knobs and feet.

The minimal view displays width, depth and sheet-envelope height using 3D dimension lines and camera-facing millimetre labels. The Case dimensions control toggles these; fitting a view includes the annotations. Detailed stack measurements remain available in the expandable concept card.

The minimal cover uses millimetre UV coordinates on its top face, matching the desktop extrusion. Normalized box UVs would stretch a small portion of the satin texture across the whole window and produce visible cloudy patches.

The front wordmark reads TŒRN micro: native 7.5 mm logo outlines followed by 3 mm Space Grotesk Regular lowercase lettering, aligned to the same baseline with a 2.5 mm gap. Both use the same recessed laser engraving appearance.

The rear wall carries the native warft_labs name and logo beside Touch 3, at its original 4.8 mm logo height. Both use the same 0.15 mm recessed engraving as the front wordmark. The outlines and counters come from the existing COMMON_3 Fusion artwork.

Four Ø12 × 2 mm flat rubber feet sit under the base, with centres 12 mm from the adjacent shell edges. They belong to the Housing layer. The aluminium case is 17 mm high; including feet it is 19 mm, and the complete assembly including knobs and feet is approximately 36.1 mm high. Dimension lines continue to measure the aluminium shell.

Dimension labels use compact 20 × 5 mm camera-facing sprites. Labels and lines use scene depth testing and are occluded by the case, cover and other solid geometry.


The 17 mm shell uses a fixed base at Y=−5.8 mm and a lid at Y=11.2 mm. The PCB and bare encoders are installed 1.7 mm below their original datum, with connector openings and the J9 plug following the board. Touch 3 and rear branding move down 3 mm with the lid. Installed clearances are 1.8 mm from encoder body to lid underside, 0.542 mm below the lowest lead tips, and 0.64 mm between the bushing and the knob counterbore shoulder (allowing 0.5 mm push travel). The cover and matrix retain their 3.2 mm / 0.4 mm thickness-and-gap stack. Viewer measurements headed “From PCB underside” remain relative to the shifted PCB; aluminium dimension lines show 170 × 170 × 17 mm. Overall height with knobs and feet is 36.115 mm.


The current narrow enclosure has exactly 160 mm between its vertical side walls (X=30.98..190.98 mm), matching the unchanged PCB width. Its exterior is 163 × 167 × 17 mm. The connector-facing wall is positioned at Z=97.5 mm so the small audio jacks reach its outer face. The formed parts are oriented as a top/end shell and base/side tray, keeping the full matrix window in the flat lid while retaining the 1.5 mm sheet and bend radii. Side-wall corner reliefs clear the roof bends. Connector bodies may deliberately extend through their access openings; the enclosure is not expanded around their total model bounds.

USB J4/J33 and microSD J8 are repositioned in the mechanical concept so their mouths project 0.05 mm beyond the corresponding wall. The original production PCB files stay unchanged; these are concept placements for an eventual board revision.

The matrix, cover, supports and rear wall move 6 mm toward the main PCB, reducing the case to 163 × 161 × 17 mm. The FPC ends at Z=22.6 mm and the PCB begins at Z=25.04 mm, leaving 2.44 mm between boards. Touch 3 and rear branding follow the rear wall; the harness route follows the matrix. Internal width stays 160 mm and installed vertical clearances are unchanged.


Modular dual USB-C: the old M11 round port is replaced by two CN-025-4P-XY latch sockets, 14 mm apart vertically at (136.5,27.5)/(136.5,13.5) mm, centred on DIN.MOD's y=20.5 mm. Bezels and cutouts follow the supplied dimension image: 16.7 × 10.3 mm front flange, 13.6 × 6.3 mm R1.3 cutout, 12 × 5.3 × 14 mm rear body. Upper host harness terminates at J34; lower POWER harness at J35 pins 1/2/3/4. The USB-HOST engraving is removed in the DXFs and native lettering snapshot. Native F3D is not regenerated for this change.


USB markings: small HOST + home icon beside the upper J34 port; POWER + lightning icon beside the lower J35 port. Markings sit at 4:30 relative to each port, at (143,21) and (143,7) mm, with 1 mm text cap height. Geometry uses the Space Grotesk Bold font outlines and filled icon contours. J35 remains a host-branch connector; the requested POWER label does not change it into J4's device/power interface. Native F3D is unchanged.


USB markings are icons only: home on the upper J34 socket and lightning on the lower J35 socket. Each is 0.9 mm high, on the bezel’s lower-right corner, with no text. These are component bezel markings in the viewer; the panel DXFs have no HOST/POWER engraving beneath the sockets.


USB markings are icons only on the front plate: a 2.2 mm home icon beside the upper J34 port and a 2.2 mm lightning icon beside the lower J35 port. Each sits beyond the bezel at the same lower-right angle, offset +7.9/−4.655 mm from its port centre. These are panel engravings, with no text or markings on the components.

All three layouts offer the same compact, depth-tested dimension annotations under Case dimensions. Desktop dimensions use the CAD plate envelope (166.4 × 166 × 31 mm), excluding controls and connectors. Modular dimensions show the 182.5 × 128.5 mm panel and total installed depth, including the PCB and connector bodies, excluding cable harnesses; width/height lines sit on the front plane for front-view readability. Values round to two decimals.

The Minimal mechanical concept remains available at `?layout=minimal` but is omitted from layout navigation. Background choices are Dark oak / window light, Blue sketch and Grainy white-grey; Modular offers only Blue sketch and Grainy white-grey. Settings persist separately for Modular. A low-resolution photographic sphere surrounds the oak scene, with far-depth projection so adaptive CAD clipping never cuts it off. A real textured desk receives the device's shadows. Textures load only when oak is selected; the scene uses one fixed daylight rig, no additional shadow maps, postprocessing or animated props. Modular orbit uses panel-vertical −Z as its rotation axis. A small filled native warft_labs logo/wordmark is rotated 90° clockwise on the frontplate's exposed upper-left strip, clear of the matrix cover (viewer model only).

Modular inspection restores the pre-scene studio environment, 0.72 environment intensity, 0.52 hemisphere light, and original 1.72 / 0.62 / 0.78 key / fill / rim intensities and offsets. The rig follows the camera through front/rear/edge orbits; the additional ambient flood has been removed. Its moving rig casts no dynamic shadows, avoiding stale cached shadows and per-frame shadow-map updates. Desktop and Minimal retain the fixed window-light setup.

Blue sketch is the default in standalone and embedded views. Background preferences use v2 keys so earlier oak defaults migrate to blue once; subsequent explicit selections persist independently for Modular.

The **Assembled / Exploded / Side by side** controls separate mechanical units
in either layout. Exploded uses up to four shared mechanical levels and spreads parts outward
from the assembly centre, preserving their original left/right and front/back sides. Side by side lays panels flat and nests boards, accessories
and cable tails with 6 mm clearance. It tries quarter-turn rotations and several
packing widths, filling the space beside thin cable tails to reduce wasted area. Soldered PCB components stay on their boards. Harnesses unplug from the carrier and keep their assembled lead lengths.
In Side by side they extend toward the bottom of the floor layout, with space
reserved for each lead; in Exploded they hang down from their component.
Touch 1–5 pack as one harness in Side by side: each lead remains attached to
its own electrode and fans into the single shared J13 plug, retaining its length.
Cable ownership is explicit for touch studs, panel jacks, matrix, battery and speaker.
Their original routing and plugged connections return in Assembled. Case dimensions are available only in Assembled.
Share an arrangement with `?arrangement=exploded` or
`?layout=modular&arrangement=side-by-side`.


The **download models** button above the catalog search downloads
`assets/toern-models.zip`. It includes complete Desktop, Modular and Minimal GLB
assemblies with named component nodes, all original viewer models/data and
procedural source, the encoder STEP sources and applicable license notices.
Assemblies use glTF metre units and include generated accessories and cables;
browser-only lighting/diffusion effects are not exported.

After changing models or shared viewer files, rebuild the pack with
`npm run build:models --prefix tools/board-explorer`, open the printed local URL
and click **Build model pack**. The browser exports the same geometry used by
the viewer; the local builder writes one ZIP after receiving all three assemblies.
Run `python3 tools/board-explorer/scripts/check-model-pack.py` to verify its
integrity, source hashes and required component geometry. Standalone deployment
runs this check and rejects an outdated pack. Sync the website copy afterward.


Teensy inspection separates U6, its two 24-pin male rows, and all four existing
low-profile 1×12 sockets J28–J31 into independent units. **Teensy headers &
sockets** controls the six mating hardware parts separately from the module.
The original assembled positions and solder domes remain unchanged.

The PHR cable housings in `jst-ph.js` follow the manufacturer’s
[PH drawing, page 3](https://jst.es/wp-content/uploads/2025/06/ph-connector.pdf):
2 mm pitch, 6.85 mm housing height, 4.5 mm depth, and widths 5.8 / 7.8 / 9.8 /
11.8 mm for 2 / 3 / 4 / 5 circuits. These are original viewer geometry based on
the published dimensions, with wire-entry bores, contacts and retention details.
Every populated lead terminates at a specific housing port; each plug moves as
one rigid part. Main cable runs stay straight; short service bends beside a
shared plug retain unequal lead lengths without separating the terminals.

Side-by-side uses a fitted 4096 px PCF shadow map with 0.025 mm normal bias for
thin leads. The receiver follows the laid-out model envelope; the assembly-wide
fake AO is omitted. Oak uses its actual table surface to avoid a doubled shadow.
Modular uses a fixed floor light rig during this arrangement so cached shadows
stay aligned while orbiting.

### Housing geometry follows the cutting DXFs

`build-housing.py` reads `hardware/housing/32_16/{32_16,COMMON}.dxf` directly;
`build-modular.py` reads the corresponding modular DXFs. Rebuild both JSON
assets with the CAD Python environment, then run
`scripts/check-housing-dxfs.py` before exporting the model pack. This compares
cuts, engraving and surface holes to the DXFs within 0.02 mm tessellation
tolerance. The assets record source SHA-256 hashes; model-pack validation
rejects stale assets if a cutting DXF changes. Regenerate the GLB model pack
and synchronize the website embed after a housing update.
