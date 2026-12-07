# RevJ alternate USB host header

J34 is a top-entry JST PH header, B4B-PH-K-S(LF)(SN), with 2.00 mm pin pitch. Pin 1 is at (76.85, 44.34) mm. The pin row runs in the positive Y direction, 10.85 mm right of J18. The two ports share Teensy 4.1 host power and ground. The two 56 kΩ pull-ups remain on J33's CC pins. [JST PH datasheet](https://www.jst.com/wp-content/uploads/2021/08/ePH-new.pdf) · [PJRC Teensy 4.1 pinout](https://www.pjrc.com/teensy/card11b_rev4_web.pdf)

| J34 pin | Signal |
| --- | --- |
| 1 | 5V-HOST, USB VBUS |
| 2 | USB D− |
| 3 | USB D+ |
| 4 | GND |

JP2 selects D− and JP3 selects D+. Both selectors have factory copper bridges from pads 1 to 2 for J33. With the board unpowered, cut both 1–2 links and bridge both 2–3 links to use J34. Verify each cut and bridge with a meter before powering up. Keep only the selected host receptacle in use. For a remote USB-A receptacle, wire by signal and use a short harness with a twisted D+/D− pair.

## Layout and validation

- The added data traces are 0.15 mm wide on F.Cu and In2.Cu. Each J34 data leg uses one 0.50 mm via with a 0.30 mm drill, in addition to the plated header contact. The parallel section is 4.96 mm long with 0.15 mm edge spacing. The selector-to-header copper centerlines measure 14.89 mm for D− and 17.82 mm for D+. This is a 2.93 mm difference in the added segment alone. Connector, via barrel, cable and Teensy module contributions are outside those lengths.
- The VBUS branch is 0.60 mm wide. J34 ground connects to the refilled GND zones. Local 3.3 V, encoder signals and two digital traces were moved around the new connector and selectors. The existing component placement, board outline, pogo contacts and the USB-device circuit were preserved.
- Backplane DRC with refill and schematic parity found zero unconnected items and the same findings as the baseline. Its two existing errors are the J28/J29 and J30/J31 courtyard overlaps. It also reports the prior U6 footprint identifier mismatch and four device-port J4 thermal warnings. Backplane ERC findings are unchanged.
- KiCad 9.0.5 opened and checked both files with zero PCB DRC errors and zero unconnected items. Its four additional warnings visible after this refill are the same J4 thermal warnings reproduced by refilling the baseline in Backplane. Existing parity findings are unchanged for each runtime. The schematic netlist comparison found exactly the eight intended changes in the [netlist delta](netlist-delta.json).
- Cable fit in the enclosure, impedance and USB enumeration or throughput have yet to be verified on hardware.

[Before layout](before-layout.png) · [After layout](after-layout.png) · [Schematic detail](host-schematic.png)
