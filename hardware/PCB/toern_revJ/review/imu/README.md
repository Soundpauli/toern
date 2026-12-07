# RevJ IMU

U17 is an ST LSM6DSV16XTR fitted by default on the main revJ carrier. Its center is at X 129.00 mm, Y 56.50 mm on the front, between encoder headers J21 and J22. The 25 mm encoder module covers this location in plan. The fitted encoder assembly sets the final mechanical clearance.

| Ref | Part | Function |
| --- | --- | --- |
| U17 | ST LSM6DSV16XTR | Six-axis IMU |
| C40 | Murata GRM155R71C104KA88D | 100 nF at VDD_IO |
| C41 | Murata GRM155R71C104KA88D | 100 nF at VDD |

The IMU connects directly to the carrier's 3.3 V rail and existing 3.3 V I²C bus on Teensy D18/D19. CS is high and SA0 is low for 7-bit address `0x6A`. SDx and SCx are grounded for basic Mode 1. INT1, INT2 and the unused auxiliary interface pins have no signal connection. R12 and R13 provide the existing I²C pull-ups. Polling can use the existing bus without an extra Teensy GPIO.

The 0.5 mm pitch footprint uses the manufacturer's package pin order, 0.575 × 0.35 mm copper lands and 0.05 mm mask expansion. The two bypass supply traces are 1.20 mm and 1.80 mm from pad center to pad center, with adjacent ground vias. The added SDA and SCL stubs measure 1.24 mm and 3.59 mm of top-side copper and use one via each. The existing bus runs and all previous footprint placements are preserved. [ST datasheet](https://www.st.com/resource/en/datasheet/lsm6dsv16x.pdf) · [ST mounting guidelines](https://www.st.com/resource/en/technical_note/tn0018-surface-mounting-guidelines-for-mems-sensors-in-an-lga-package-stmicroelectronics.pdf)

Backplane and KiCad 9.0.5 reported zero unrouted items and the same DRC, schematic parity, and ERC findings as their respective pre-change baselines. The schematic netlist delta contains only U17, C40 and C41. Firmware sampling and physical fit were outside this PCB change.

[Schematic detail](schematic.png) · [Layout detail](layout.png) · [Netlist delta](netlist-delta.json)
