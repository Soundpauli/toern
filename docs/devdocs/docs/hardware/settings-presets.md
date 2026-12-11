# Global settings backup and presets

Open **ETC → SETS**. Encoder 1 selects slot **01–99**; encoder 2 selects the action; press encoder 3 to execute. Encoder 4 retains menu navigation. Saved slots show green; empty slots show yellow. Encoder 2’s indicator matches the selected action: SAVE green, LOAD cyan, RSTR orange, DFLT red.

| Action | Behaviour |
| --- | --- |
| SAVE | Save current global settings to `/settings/preset-01.txt` through `/settings/preset-99.txt`. |
| LOAD | Validate and load the selected preset, preserving this device's matrix configuration. |
| RSTR | Restore the last valid automatic SD backup, even when EEPROM is already initialized. |
| DFLT | Apply factory global preferences, preserving the physical matrix configuration. No sample or pattern files are deleted. |

Operations stop playback and wait until audio has settled. Recording blocks the operation and displays BUSY. WAIT means pending; DONE confirms success; ERR means the operation failed. Existing presets can be overwritten; each keeps its preceding version as `.bak`.

The snapshot includes all 60 global menu-settings bytes, selected sample-pack ID, eight SP0 voice-source flags, channel output routing, all LGHT controls/mode, output drive (DRV), and audio migration state. Pattern contents, per-voice sound parameters, tempo/session state, sample audio and `scheme.txt` colour definitions remain in their separate pattern/kit/SD files; presets select the colour scheme but do not embed its custom definition. Back up the entire SD card to preserve those assets too.

## Automatic persistence

Ordinary changes are queued while playback/recording is active. Once stopped and audio is idle, pending EEPROM writes are flushed and `/settings.txt` is refreshed after the approximately 1.5-second debounce. DRV now participates in this process. SAVE explicitly stops playback and flushes pending settings before creating the preset. Removing power while settings are still pending can lose those latest edits.

Automatic backups and manual presets use the same `TOERN_SETTINGS_V2` format: an explicit version, fixed payload length, CRC32 over every field, and strict value checks. The existing 60-byte USB CONFIG format remains compatible. V1 automatic backups remain readable and migrate on the next save; missing newer fields receive defaults.

Each save writes `.tmp`, closes and reads it back, verifies the CRC and contents, then retains the valid current file as `.bak` before promoting `.tmp`. Recovery tries the main file, temporary file, and previous file, in that order. This handles interrupted writes/renames without relying on one file. It cannot protect against loss or corruption of the entire SD card.

At boot, an invalid EEPROM initialization marker triggers SD recovery. Manual LOAD/RSTR also work with valid EEPROM. The desired snapshot is made durable on SD before applying EEPROM changes; the marker stays invalid until EEPROM contents have been verified. Successful restore reapplies audio, routing, colours, LGHT, sample-pack selection and SP0 voice sources. A current, valid matrix layout is preserved; if unavailable during boot recovery, the backup supplies it.

Before LOAD/RSTR/DFLT, `/settings-before-load.txt` records the settings being replaced. Ordinary automatic saves leave that rollback copy alone. LOAD/RSTR/DFLT do not resume playback automatically.
