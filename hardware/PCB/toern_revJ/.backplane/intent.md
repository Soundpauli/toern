# Goal

Build the Toern revJ carrier around the Teensy 4.1 and keep the design usable in KiCad 9.0.5.
Fit the LSM6DSV16X and its bypass capacitors as standard parts between J21 and J22 on the main revJ carrier.

# Parts

- Toern revJ carrier, this folder. Teensy 4.1, audio and encoder interfaces.

# Notes

- Keep J33 as the default USB host port. Use the vertical JST-PH J34 to cable the same host interface to a remote receptacle when J33 is inaccessible.
- Fit the vertical JST-PH J35 immediately left of J34 for direct cable access to J33's USB host signals. Align their top edges and keep J34 fixed.
