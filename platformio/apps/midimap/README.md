# MIDIMAP

Included in the standard builds `teensy41` and `teensy41-modulr` and the Beta wizard defaults. The isolated profile is `teensy41-app-midimap`. The app starts off and requires USB host support.

For the [SMC-Mixer](SMC-Mixer.md), press E1 to use the built-in preset when there is no map or backup on SD. An unrecognized controller shows NO MAP in this mode. A damaged file without a usable backup disables activation.

Connect the controller to a computer and open [map.toern.live](https://map.toern.live/) in a desktop browser supporting Web MIDI and Web Serial. Select the input and click MIDI Learn before moving each control. SMCMIX preset loads a 51-row example. Use momentary buttons. A latching controller that sends alternating 127 and 0 will only trigger a toggle on every second press.

Stop playback, preview and recording. Switch MIDIMAP off. Connect TŒRN to the computer over USB, close other serial tools and send the mapping. Alternatively copy the downloaded file to the root of the SD card and reboot. Move the controller to the TŒRN USB host, select APPS → MIDIMAP and press E1. E4 leaves mapping active. The app starts disabled after reboot. ON means a USB MIDI interface is connected. User-supplied maps accept any controller identity. While enabled it owns the shared MIDI interface exclusively. Only virtual cable 0 is read.

## File

UTF-8 without BOM, ASCII fields, LF or CRLF. Each row gives message type, 1-based MIDI channel, number, action, target or 0, mode, LED feedback (0/1). Up to 128 distinct sources, 8192 bytes total.

```csv
TOERN-MIDIMAP,1
cc,1,7,volume,1,absolute,0
bend,2,0,volume,2,absolute,0
cc,1,16,turn,1,sign,0
note,1,40,mute,1,button,1
note,1,41,single,1,button,0
note,1,42,filter,1,button,0
note,1,43,fn,0,button,0
program,1,5,play,0,button,0
note,1,44,press,2,button,0
cc,1,18,encoder,4,twos,0
bend,3,0,touch,4,upper,0
cc,1,20,page,0,absolute,0
```

- Volume uses CC or 14-bit pitch bend (number 0). Only exact zero mutes. The existing physical slider ownership rules apply.
- `press` targets E1–E4 and `touch` targets T1–T5. Holds combine per target until the last release. These actions follow the active panel context. `encoder` turns E1–E4. `turn` retains the 8-strip SMCMIX behavior.
- `page` selects the edit page by absolute position. `prev`, `next` and `note` step pages or toggle the note at the cursor. These four commands apply in DRAW and SINGLE. `playpause` toggles playback and `muteall` toggles the global mute gate.
- Pitch bend (number 0) supports every action. Use absolute for continuous controls. For switches, upper presses at 12288 and releases below 11264. Lower presses at 4096 and releases above 5120. Center releases both. One source maps to one action.
- Both turn actions use CC or absolute pitch bend. Positive/negative unit pairs are 1/65 for sign, 1/127 for twos, 65/63 for offset. Absolute sends the difference from the previous value. The first reading sets the reference. Turns act on Fast Filter in the grid, with SMCMIX contextual navigation on 4–8.
- Mute, single and filter toggle voice 1–8. Play, pause, left, right, down, up, menu and back use target 0. Sources can be note, cc or program. Record, fn, press and touch require a source with release. Use Note Off, CC zero or return pitch bend to center. Multiple holds are combined until the last release.
- Feedback sends 0 or 127 to the same note or CC for mute, single, filter, play, pause, record, fn, playpause, muteall and menu. Enable only if the controller does not echo output to its MIDI input.

## Transfer

The editor sends `MAP BEGIN`, one `MAP ROW <row>` per mapping and `MAP SAVE <crc32>`. Each line requires its matching OK MAP response. CRC32 covers the entire file including header and final LF. Only SAVE performs SD I/O. The firmware validates the complete mapping, writes and verifies /midimap.tmp, backs up /midimap.csv to /midimap.bak, then renames the new file and activates it in memory. Boot attempts the backup if the primary file cannot be loaded. A FAT rename sequence cannot guarantee recovery from power loss. Keep an exported copy.

Run `python3 _debug/run_tests.py test_midimap.py test_smcmix.py` from the repository root. Editor sources are in tools/map. The web server also serves the two build outputs as firmware/standard.hex and firmware/modulr.hex.
