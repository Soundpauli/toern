# MIDIMAP

Build with `pio run -d platformio -e teensy41-midimap` or `-e teensy41-modulr-midimap` for EXTTOUCH. Both add MIDIMAP to the standard apps. The isolated profile is `teensy41-app-midimap`.

Connect the controller to a computer and open [map.toern.live](https://map.toern.live/) in a desktop browser supporting Web MIDI and Web Serial. Select the input and click MIDI lernen before moving each control. SMCMIX-Beispiel loads a 51-row example. Use momentary buttons. A latching controller that sends alternating 127 and 0 will only trigger a toggle on every second press.

Stop playback, preview and recording. Switch MIDIMAP off. Connect TŒRN to the computer over USB, close other serial tools and send the mapping. Alternatively copy the downloaded file to the root of the SD card and reboot. Move the controller to the TŒRN USB host, select APPS → MIDIMAP and press E1. E4 leaves mapping active. The app starts disabled after reboot. ON means a USB MIDI interface is connected. It does not check the device identity. While enabled it owns the shared MIDI interface exclusively. Only virtual cable 0 is read.

## File

UTF-8 without BOM, ASCII fields, LF or CRLF. Each row gives message type, 1-based MIDI channel, number, action, voice or 0, mode, LED feedback (0/1). Up to 128 distinct sources, 8192 bytes total.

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
```

- Volume uses CC or 14-bit pitch bend (number 0). Only exact zero mutes. The existing physical slider ownership rules apply.
- Turn uses CC. Positive/negative unit pairs are 1/65 for sign, 1/127 for twos, 65/63 for offset. Absolute sends the difference from the previous value. The first reading sets the reference. Turns act on Fast Filter in the grid, with SMCMIX contextual navigation on 4–8.
- Mute, single and filter toggle voice 1–8. Play, pause, left, right, down, up, menu and back use target 0. Sources can be note, cc or program. Record and fn require note or cc, with zero or Note Off for release. Multiple holds are combined until the last release.
- Feedback sends 0 or 127 to the same note or CC for mute, single, filter, play, pause, record, fn and menu. Enable only if the controller does not echo output to its MIDI input.

## Transfer

The editor sends `MAP BEGIN`, one `MAP ROW <row>` per mapping and `MAP SAVE <crc32>`. Each line requires its matching OK MAP response. CRC32 covers the entire file including header and final LF. Only SAVE performs SD I/O. The firmware validates the complete mapping, writes and verifies /midimap.tmp, backs up /midimap.csv to /midimap.bak, then renames the new file and activates it in memory. Boot attempts the backup if the primary file cannot be loaded. A FAT rename sequence cannot guarantee recovery from power loss. Keep an exported copy.

Run `python3 _debug/run_tests.py test_midimap.py test_smcmix.py` from the repository root. Editor sources are in tools/map. The web server also serves the two build outputs as firmware/standard.hex and firmware/modulr.hex.
