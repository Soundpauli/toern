# SMCMIX

Build with `pio run -d platformio -e teensy41-smcmix` to include SMCMIX with
the usual apps. Use `teensy41-app-smcmix` for the mixer app alone.

Connect the M-VAVE SMC-Mixer by USB to the TŒRN **host** port and put the mixer
in DAW mode. Open **APPS → SMCMIX** and press **E1** to enable the app. **WAIT**
means the app is enabled and waiting for the mixer. **ON** means it sees the
USB MIDI device. Press **E4** to leave the screen and continue mixing in DRAW
or SINGLE. Enable SMCMIX after each boot. Related M-VAVE devices share the USB
ID, so leave the app off when using a different one. The firmware's shared USB
MIDI host serves one connected MIDI device at a time.

| Mixer control | TŒRN |
| --- | --- |
| Faders 1–8 | Voice volumes CH1–CH8, in the current global or page mix |
| M 1–8 | Toggle the corresponding voice's mute |
| S 1–8 | Toggle solo for that voice. Multiple voices can be soloed. Tap the last lit S to end solo |
| Encoders 1–8 | Turn the FastFilter assigned to that voice |
| PLAY / PAUSE | Start from the beginning / pause |
| REC | Control recording for the selected voice in DRAW or SINGLE. Hold and release follow the current REC settings |
| Rewind (⏪) | Hold for TŒRN FN. A compatible profile that sends MCU Shift (note `0x46`) can use that input too |

To assign a FastFilter, open FILTER for that voice and briefly press the
TŒRN encoder under the parameter you want the mixer knob to control.

Solo is temporary and respects existing mutes and the INST/NEXT mute setting.
The mixer lights show mute, solo, transport, recording and FN state. On MODULR,
a built-in NeoSlider takes precedence over the external fader while it is away
from the bottom stop.

The stock SHIFT key is used by the mixer for its own mode selection. The app
uses the Rewind button as FN on the stock DAW profile. See the [mixer manual](https://manuals.plus/m/df9265c90397422accfe2c054b1b117bdbe671d267ff7d41efec9eedf9877b4a.pdf)
and [Mixxx's SMC-Mixer MIDI mapping](https://raw.githubusercontent.com/mixxxdj/mixxx/main/res/controllers/MVave-SMC-Mixer.midi.xml).
