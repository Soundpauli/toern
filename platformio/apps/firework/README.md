# FIREWORK — matrix rockets and sample bursts

FIREWORK pauses the sequencer and paints a black matrix. Rockets leave from the
left bottom, the right bottom, or somewhere between. Some fly straight and some
curve. Several rockets and bursts can be in the air together. Each explosion
triggers one sample voice, cycling through voices 1–8.

About one explosion in three may be cut by the matrix edge. The others stay
inside the matrix. Each burst is randomly either a round ring or a set of
spokes. The shape keeps opening and fades as it grows. Burst colours change
from rocket to rocket. Now and then, 2027 fades in behind the rockets as white
digits with a red halo.

| Control | Action |
| --- | --- |
| Encoder 1 turn | Launch rate, 1–16 |
| Encoder 1 press | Start a recording. Press again to stop, up to 6 seconds. Voices stay silent while it records |
| Encoder 2 | Rockets per salvo, 1–2 |
| Encoder 4 or touch 1 | Return to APPS |

A stopped take is split at silence onto voices 1–8. Each slice starts at the
sound and keeps the decay until that sound has gone quiet, so the sample plays
immediately and does not cut off early. Up to eight slices are kept, in order.
Later voices stay as they were when the take has fewer sounds. The slices are
saved like other recorded takes.

The capacitive `teensy41-no-usbhost` build includes FIREWORK. Other profiles keep
`TOERN_APP_FIREWORK=0` unless the flag is set. `teensy41-base` disables it.
Standalone build: `pio run -d platformio -e teensy41-app-firework`.

The engine lives in `firework_engine.ino.h`. While FIREWORK is open the LED
presenter runs at 60 fps, then returns to the normal 30 fps UI rate on exit.
At most three rockets stay in the air. Rockets and sparks are split across
neighbouring LEDs with the same coverage idea as the boot waves. The pool is
three rockets and three bursts and does not allocate.
Host coverage is `python3 _debug/tests/test_firework_app.py`.
