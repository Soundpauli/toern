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

From this directory, run `python3 extract.py` and `python3 prepare.py` after changing the revJ PCB. These read `hardware/PCB/toern_revJ/toern_revJ.kicad_pcb`; they do not edit the hardware source. Regenerate `assets/revj.glb` with KiCad's GLB export using components, pads, soldermask, silkscreen and STEP substitution, then sync the website embed. Geometry and metadata must come from the same PCB snapshot.

The module models come from `hardware/PCB/i2cencoder_v2_1/extra/upstream/Hardware/STEP/EncoderI2Cv21.step` and `RGB encoder.step`. The upstream module STEP does not include the local TC2030 ICSP change. Preserve `assets/encoder-NOTICE.txt` and `assets/encoder-LICENSE.txt` when redistributing. Three.js includes its MIT license in `vendor/three/LICENSE`.

## Netlify deployment

For `inside.toern.live`, publish the standalone entry point and runtime assets:

```sh
python3 tools/board-explorer/scripts/deploy-inside.py
```

Do not upload `website/board-explorer/` to this host: that directory is the marketing iframe embed. Its layout intentionally hides the catalog and gives the canvas the full frame. The standalone page uses a fixed-width catalog next to the canvas on desktop and Parts/Details sheets on mobile.

For the standalone tool, use a separate Netlify project with this folder as its publish directory and no build command. Do not publish this directory over the marketing site's root.

The marketing website target supplied for this task is `shiny-sherbet-23986f`. Once signed into an account with access, publish the complete existing `website/` directory to that project, including its existing functions and assets. The current CLI account could not access that project, so no production deployment was performed as part of this change.
