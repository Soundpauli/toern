# SMC-Mixer preset for MIDIMAP

With no midimap.csv or midimap.bak on the SD card, MIDIMAP uses its built-in 51-row preset for USB ID 4353:4B4D. A custom file takes precedence. The web editor's SMCMIX preset recreates this layout for editing.

Connect the M-VAVE SMC-Mixer by USB to the TŒRN **host** port and put the mixer
in DAW mode. Open **APPS → MIDIMAP** and press **E1** to enable the app. **WAIT**
means the app is enabled and waiting for the mixer. **ON** means it sees the
USB MIDI device. Press **E4** to leave the screen and continue mixing in DRAW
or SINGLE. Enable MIDIMAP after each boot. Related M-VAVE devices share the USB
ID, so leave the app off when using a different one. The firmware's shared USB
MIDI host serves one connected MIDI device at a time.

## Buttons in DAW mode

| Physical button | MIDI note(s) | TŒRN |
| --- | --- | --- |
| R 1–8 | `0x00–0x07` | Open or close FILTER for CH1–CH8 |
| S 1–8 | `0x08–0x0F` | Open SINGLE for that voice. Press its S again to return to DRAW |
| M 1–8 | `0x10–0x17` | Toggle mute on CH1–CH8 |
| Square 1–8 | `0x18–0x1F` | Free |
| Channel left `<<` | `0x2E` | Exit to DRAW |
| Channel right `>>` | `0x2F` | Open MENU. In MENU, confirm like a short TŒRN E4 press |
| Transport Rewind | `0x5B` | Hold for TŒRN FN |
| Transport Fast Forward | `0x5C` | Free |
| Pause | `0x5D` | Pause playback |
| Play | `0x5E` | Start playback from the beginning |
| Rec | `0x5F` | Record the selected voice in DRAW or SINGLE, following the current REC settings |
| Up / Down | `0x60 / 0x61` | Move the grid cursor vertically. In MENU, move through pages |
| Left / Right | `0x62 / 0x63` | Move the grid cursor horizontally. In FILTER, move through filter pages |
| SHIFT | Hardware mode selection | A profile sending MCU Shift (`0x46`) can use this for FN |
| BT | Hardware Bluetooth control | Hold to toggle wireless |

The separate Channel Left/Right and Rewind/Fast Forward buttons send different
MIDI notes. See [Mixxx's SMC-Mixer MIDI mapping](https://raw.githubusercontent.com/mixxxdj/mixxx/main/res/controllers/MVave-SMC-Mixer.midi.xml).

## Faders and encoder turns

| Control | DRAW / SINGLE | FILTER | MENU |
| --- | --- | --- | --- |
| Fader 1–8 | Volume CH1–CH8 | Volume CH1–CH8 | Volume CH1–CH8 |
| Encoder 1–3 | FastFilter CH1–CH3 | Free | Free |
| Encoder 4 | FastFilter CH4 | Filter pages | Menu pages |
| Encoder 5–8 | FastFilter CH5–CH8 | TŒRN E1–E4 | TŒRN E1–E4 |

To assign a FastFilter, open FILTER for that voice and briefly press the
TŒRN encoder under the parameter you want the mixer knob to control.

Moving a fader shows its level on the grid. The bottom stop mutes that voice and lights M. Raising the fader unmutes it.

The mixer lights show mute, the active SINGLE voice, the open FILTER voice, MENU, transport, recording and FN state. On MODULR,
a built-in NeoSlider takes precedence over the external fader while it is away
from the bottom stop.

The stock SHIFT key is used by the mixer for its own mode selection. The app
uses the Rewind button as FN on the stock DAW profile. See the [mixer manual](https://manuals.plus/m/df9265c90397422accfe2c054b1b117bdbe671d267ff7d41efec9eedf9877b4a.pdf).
