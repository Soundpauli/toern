# Desktop panel revision — 2026-12-01

Run `PanelRevision.py` through Fusion’s Scripts dialog with the housing document active. It updates the `16_16` and `32_16` source sketches and exports `../fusion_geometry.json` and `../../toern_final_v3_modular.f3d`. Document attributes prevent repeated scaling. A backup archive is written to `/tmp/toern_before_panel_revision.f3d` before the first edit.

`outlines.json` contains vector outlines traced from the supplied microphone, line-arrow and chain references, plus the sun and clock. The chain is rotated 90 degrees. Reference icons finish at 3.2256 mm high; existing headphones and chevrons shrink by 20% about their centres. The TŒRN and MIDI logos retain their sizes.

PJ1 is removed. PJ2 is centred at sketch X 93.7441056263 mm above the SD slot; the explorer preserves PJ2–PJ5 identifiers. HOST and POWER use installed Bebas Neue with Fusion’s Bold text style and are centred at the corresponding USB port X coordinates. The follow-up adjustment rotates CLOCK 180 degrees about its centre and moves ON/OFF across S1 with a 180-degree rotation; the label retains its distance from the switch centre. `validation.json` records font, placement and scale settings.

After exporting, regenerate the three single-layer DXFs, the packed four-set layout with `nest_plate.py`, the explorer housing using `tools/board-explorer/build-housing.py`, and the website copy with `scripts/sync-website.py`. Explorer engraving pockets retain their 0.2 mm recess.
