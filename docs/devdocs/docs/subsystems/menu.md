---
sidebar_position: 3
title: Menu system
description: Nested menu state machine and settings surfaces.
---

# Menu system

[`toern_menu.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_menu.ino) implements the on-device settings UI entered via the `MENU` mode.

## Structure

Top-level pages fan into submenus flagged by booleans such as:

- `inLookSubmenu`
- `inRecsSubmenu`
- `inMidiSubmenu`
- `inVolSubmenu`
- `inEtcSubmenu`

MODES, ETC and PREFS → ADVANCED share `inEtcSubmenu` and `currentEtcPage`; `currentSystemMenuGroup` selects the active page array. `systemMenuParentPage()` restores MODES, PREFS or ETC when leaving. Each other family has a `current*Page` index. Exiting restores draw vs single via `menuEnteredFromSingleMode`.

## Notable ETC behavior

**Menu → ETC → WEB** shows **WEB** / **WAIT** / **OK**. The USB serial server (`toern_sd_serial.ino`) is polled from `loop()` on every screen, and only after a host program has opened the port.

## Menu hierarchy

- **VOLUME:** MAIN, GAIN, LINE-OUT, DRIVE, PREVIEW, SPEAKER, BASS. DRIVE is setting ID 66: encoder 3 edits 0–6 dB, default 0, persisted at `EEPROM_DATA_START + 61`. It applies `outputDriveGain()` to the main output route before limiting. This offset is outside the older 60-byte settings transport block; do not silently append it to that protocol. BASS is setting ID 75: encoder 3 and its click select OFF/ON, default OFF, persisted at `EEPROM_DATA_START + 70`. Codec `enhanceBass` runs only while the saved switch is ON and the speaker amp is off, with the complementary high-pass bypassed and cutoff 150 Hz. SPEAKER ON keeps the saved BASS value and uses the I2S phantom-bass streams instead.


- **PREFS:** VIEW, CURSOR, DRAW, MUTE, SWAP, SUB-PATT, LEDS, ADVANCED. CURSOR selects NORM, CHNR, or COLOR. COLOR keeps the DRAW base wash dark except on the voice row the cursor rests on, draws other voices’ notes in the muted base color in FULL, keeps the selected FULL row on the base wash even where another voice’s note lies, dims the other voices’ EASY home-row notes, keeps the focused EASY voice in the voice colour, leaves an EASY home-row cell on the base wash when that voice has no note, shows only the current voice in SINGLE, and keeps a muted selected row lit. The default grid assigns encoder 2 to volume, encoder 3 to pages, and FN + encoder 4 turn to fast filter. MUTE controls INST/NEXT timing; LEDS controls brightness and displays only its numeric value, without a brightness bar. SUB-PATT is persistent, defaults OFF and is selected with encoder 3. See [A–H subpatterns](./sd-storage#ah-file-subpatterns).
- **REC:** INPUT, MIC, HP-FILT, LINE-IN, TRIGGER, CLEAR.
- **MIDI:** CHANNEL, TRANSPORT, SEND, RECEIVE, FOLD, SYNC, PPQN-IN, PPQN-OUT, SIDE-CH, REPLACE. Encoder 2 edits the green/red SYNC timing value and holds for play/pause; encoder 3 selects the yellow >/< direction in the first-row SYNC title. Each indicator matches its control.
- **MODES:** FLOW, P-MODE, LOOP, V-MODE, CHILD. On P-MODE, the screen shows one value at a time. Encoder 3 selects OFF, ON, or NEXT. Encoder 2 shows PAGE (orange, default) or GLOB (cyan) while P-MODE is ON or NEXT; while OFF that view is blank. SONG is started by the SONG app (`patternMode` 2) and is not a menu choice. OFF always uses the live mix. See [page volume and mutes](./sd-storage#pmod-live-gain-and-per-letter-page-mutes).
- **APPS:** all compiled UI apps. The default profile includes AGENT, KITTY, NOVATION and REMOTE. SONG, AUTOGEN, MP3-PLAY, PAINT, PONG and DEMO-BTN are opt-in; DEMO-BTN stays last when compiled. Turn encoder 4 to browse, short-press to launch, hold to return. Each launch entry has one navigation indicator and no action text. See [APPS](../apps/overview).
- **ETC:** INFO, WEB, BATTERY, CPU+MEM, SETS, RESET. [SETS](../hardware/settings-presets) provides numbered global-settings presets and manual backup restore. RESET → RVRB sets reverb and bitcrusher controls to zero/bypass on all voices, preserving the other sound settings and notes. Turn encoder 3 to select RVRB, then press encoder 2 to apply.
- **PREFS → ADVANCED:** MATRIX, LGHT, COLORS, EYES, MUTES, 2-CH, USB-PREV, HF-CUT. CPU+MEM is directly under ETC. MATRIX (setting 23) selects matrix layout/orientation; MUTES (setting 47) edits CH1–16 membership. FIRE is archived as inactive `.bak` source. Press encoder 4 on ADVANCED to enter.
- **PREFS → SWAP:** press encoder 1 (green) to apply the selected channel/octave exchange. Encoders 2/3 select the voices; hold-turn edits octave shifts. Encoder 4 and its indicator are blue and retain menu navigation; its press does not apply the swap.
- **VOLUME → PREVIEW:** encoder 3 selects ON / PRSS / SYNC and carries its state indicator. Preview volume remains on VOLUME → MAIN, encoder 2 (0–100; default 70). The former PREFS → PREVIEW leaf is removed.

Setting IDs, EEPROM offsets and audio routing are unchanged. The simulator separates these navigation groups from its historical persisted setting arrays, so existing browser settings remain valid.

## Settings backup

Menu changes can mark settings dirty (`markSettingsBackupDirty`) and later flush via `serviceSettingsBackup()` from `loop()` — keeping EEPROM/SD writes off the audio ISR path.

## Adding a menu item

The file list and the EEPROM offset table are in [Firmware edits](../contributing/firmware-edits). Short version: a free `mainSetting` id, a `MenuPage` row, a draw `case`, an encoder `case`, and a new EEPROM offset at the end of the settings block if it must survive reboot.

## Current labels

Root families: **PATTERN, KIT, SAMPLE, BPM, VOLUME, PREFS, REC, MIDI, MODES, ETC, APPS**. MIDI uses **CHANNEL**, **FOLD**, **REPLACE** and **SIDE-CH** for voice selection, pitch folding, occupied-cell overwrite and selected-voice analog trigger output. REC → TRIGGER is the existing recording-trigger setting, a separate control. Internal identifiers and EEPROM offsets retain their historical names.

A green animated checkmark confirms a successful manual pattern or kit save; a red animated cross signals failure. PATTERN slot occupancy is communicated by colour, with no USED/NEW status text. The NEW generator remains a separate screen when loading an empty numbered slot.

### TOUCHY performance mode

MENU → APPS → KITTY launches the app-owned five-pad instrument through the registry. It pauses sequencing, borrows/restores voice levels, and uses the existing sample browser, filter and fast-record services. Its mode, renderer and controls live under `platformio/apps/touchy/`, not in the menu/UI core. A long encoder-4 press disables the home app and returns to the APPS list. The entry hold is consumed until release. See the [app guide](../apps/overview) and the [Touchy README](https://github.com/Soundpauli/toern/blob/main/platformio/apps/touchy/README.md) for all gestures and lifecycle details.

TOUCHY pad input latches after a hit and rearms only after 60 ms continuously at or below the normal press threshold. The prior 70% release threshold was too low for some untouched pads and could leave them latched after one hit. Stable release timing still rejects brief held-pad noise. The display uses a dark 21×11 cat with a black face outline, a full leftward rainbow, and whole-pixel rendering without colour interpolation for crisp oscillation within the rightmost 20% of the panel.

### AGENT: autonomous temporary evolution

The browser simulator currently exposes **AGENT** in its shortcut menu and at **MODE → AGENT**; this is its older navigation layout, distinct from the device APPS launcher.
Click encoder 4 (Enter with device focus) to toggle it. It mirrors section order,
BPM-limited page repeats, two working pages in call/answer pairs, a clock-shaped activity/progress icon, a single buildup pair followed directly by the drop, and section-driven volume automation. It uses the browser
synth and reverb, so its sound and generation are approximations of the firmware.
Stopping, loading, or importing restores the source notes; autosave serializes
those source notes while AGENT is active. The animation demo is available from INFO with touch 3.

On device, **MENU → APPS → AGENT → encoder 4 click** toggles self-playing evolution.
**MENU → APPS → AUTOGEN** remains the separate one-shot generator with its existing
base-range and additional-page controls; encoder 1 generates. In AGENT, turning
encoders 1–3 edits scale, density and motion; the lower label follows the knob
(`SCAL`, `DENS`, `MOVE`) and the upper row shows its value, as in VOLUME → MAIN/PREVIEW.
Click encoder 3 to toggle channel assignments. Encoder 1 selects ALL (0),
channels 1–8, or synth channels 11, 13 and 14. Encoder 2 selects the displayed
kind: OFF, KICK, SNAR, HAT, CLAP, TOM, BASS, KEYS, VOIC or LEAD. ALL applies the
chosen kind to every playable channel. Assignments affect generation and volume
motion, and remain in RAM across AGENT stops; reboot restores automatic defaults.
Encoder 3 click returns to scale/density/motion; encoder 4 still toggles the
performance in either view. Its indicator is green while active. No MCP
connection is involved.

AGENT starts from the currently selected page. A workspace is allocated with
`extmem_malloc` on entry and freed on exit, preferring PSRAM and falling back to
RAM2. Allocation failure leaves the original bank and transport unchanged. No
fixed note/context workspace is reserved while AGENT is off. Its small scale,
chord/progression and arrangement tables use flash (`PROGMEM`); heavy musical
helpers execute from flash. Larger optional theory/motion libraries could be
loaded from SD on entry, but no such library or live SD traffic is required.

Two workspace pages alternate while the original bank stays untouched. The
selected source page holds the editable pink motif; two independent buffers
supply playback, displayed as virtual positions 10/11. The starting key and mode
stay fixed; edited voices refresh their source registers. Every variation refers to that motif,
rather than re-inferring a key from the preceding mutation. Strong melodic beats
fit diatonic chord tones; passing notes stay in the scale. Bass beats land on the
chord root. Harmony holds through transitions and resolves to the tonic on the
drop. CH11 chord onsets receive three distinct, ordered diatonic notes and changing inversions; low polyphonic source chords remain chords. A low monophonic CH11 source stays bass; when both mono voices are free and the voice budget
allows it, CH13/14 supply the matching chord third/fifth. Tonal sample rows are moved only to a free correctly
tuned row, avoiding off-key collision fallbacks.

Groove/variation sections lead into a supported break, one accelerating buildup,
and a drop on the next downbeat. There is no extra four-bar Fill section between
the buildup and drop. Each buildup page plays once: the complete call/answer pair
is two bars on a 16-step panel or four bars on a 32-step panel (4 or 8 seconds at
120 BPM). CH2 owns the rising roll; CH3 stays steady rather than starting an
independent first buildup. The final percussion step leaves a short breath.
Grooves and variations hold four or eight bars. Breaks retain their four-bar
policy, with slow-tempo caps and a minimum of one pass per page.

The chord progression reaches its fourth degree choice before returning to
the tonic at the drop. Call/answer inversions change without replacing correct
chord tones by independent random melodic notes. Every source chord onset is
revoiced as a chord, including onsets outside the fixed eight-step points.
Tonal voices retain the motif's raw MIDI register. The same patch tuning is
applied once to both motif and generated notes. Sample MIDI is relative to 60,
not a sampler table index. CH11 preserves the source's maximum chord size;
it does not force triads or periodic extra chord attacks. CH13/14 use small
passing-note movement and repeat phrases across 64 steps, except on source
edits and section transitions. The original note bank stays intact.
Nonstructural notes use role-dependent probabilities (roughly 60–95%); structural
anchors stay reliable unless the source explicitly specified a lower probability.
One voice is prepared per main-loop pass. The sequencer only publishes complete
pages at boundaries; late jobs repeat the playing page.

On DRAW/SINGLE, y=16 shows the two performance-page indicators: white for
playing, red for the unfinished next page, yellow for a complete waiting page.
A 5×5 clock icon at the top right (x=maxX−4…maxX, y=12…16) replaces the
numeric countdown. Its twelve-segment arc (blue in playback view, pink on the motif) measures elapsed steps across
all scheduled passes of the current page. The rim stays visible: no digit or
full-icon blink. An amber three-pixel spinner moves every 240 ms while preparing;
a steady green check indicates a ready page. A late builder holds the full ring
in its blue/pink view color with the amber spinner until a complete page can switch at a boundary. Timing is derived from
sequencer steps and `passesTotal`, so tempo changes and repeated pages remain
honest; this is musical progress, not an estimated generation duration.
An empty source gets a restrained starter. When the motif already has notes,
voices with no notes on that page are muted at start so AGENT does not treat them
as live or invite them as guests; those mutes restore on exit. Companion additions
are bounded to seven active voices unless the original already contains more.

AGENT also performs per-voice volume moves through `applyChannelControlVolume`,
the same DSP path used by the default grid volume control. A source bass, harmonic voice or kick is retained as an audible foundation through breaks and builds at no less than three quarters of its starting level. If no such unmuted, nonzero-level source exists, those transitions fall back to Groove. Muted voices are not introduced to manufacture a foundation. Supporting levels rise through the buildup, and all voice levels return together on the drop. Moves stay at or below each voice's user
ceiling and advance in small steps; muted starting voices remain muted. A manual
encoder-2 turn updates that voice's ceiling and holds automation for two seconds.
External moves synchronize the selected volume counter without being mistaken
for another manual turn or repeating DSP/feedback work. Sample readers retain
their existing amplitude-ramp path; physical fader gain/bottom stops stay effective.
Starting channel volumes, last-nonzero values, mute bytes and sample-reader gain
ownership are restored on exit before autosave. Automation state lives inside
the on-demand workspace.

AGENT does not automatically stack the touch/F/F fill engine over the generated
buildup, or schedule a second fill afterward. Manual touch fills keep their
existing two-page timing. The AGENT tests cover one-pass buildup pages, a direct
next-downbeat drop, three distinct chord tones, octave compensation, sparse and
muted sources, gain ceilings, manual holds, and exact source restoration.

AGENT automates volume only. Filter, attack and reverb settings stay under manual
control throughout the performance. Volume automation runs in the main loop at
the existing 30 ms interval, with no SD/EEPROM I/O.

Toggle OFF or pause to restore the original pattern and selected page. Opening
PATTERN, NEW, SONG or TOUCHY, changing display width, starting recording, or selecting
a file subpattern also ends AGENT. Pattern saving/loading restores the original
bank first. Deferred subpattern work is suspended while AGENT runs, and startup
is rejected while bank writes/switches are pending. Temporary notes and mutes
are never autosaved; kit and sound settings remain live. AGENT is not persisted
as an enabled preference across reboot.

`platformio/apps/agen/toern_autogen.h` owns boundary/repeat scheduling;
`apps/agen/agen_engine.ino.h` owns the background builder and temporary-bank lifecycle.
AGENT settings, assignments and status rendering are app-owned. MENU → APPS → AGENT launches
the app screen through the registry; the core only dispatches generic performance hooks. `_debug/tests/test_autogen.py` tests
both 16- and 32-step pages, late jobs, randomized phrase lengths, source safety,
empty starters, allocation failure/release, stable key, editable motif and restoration.
`_debug/tests/test_autogen_visual_music.py` renders both layouts and checks all 12 major/
minor keys, chord/bass constraints, register bounds and arrangement contrasts.
The normal generation regression remains `_debug/tests/test_generation_preserves_notes.py`.

### Input transport failures and stall diagnostics

The pinned DuPPa library previously returned `0xFF` after a failed status read,
then dispatched its bits as button/turn events. The PlatformIO patch now checks
register selection and exact read lengths, returns no status events on failure,
and requests exactly two bytes for an integer counter. Main-loop polling skips
position changes after a transport error.

`toern_i2c.cpp` records transaction failures and maximum duration. After setup,
a failure suppresses further primary-bus transactions for 8 ms, or 100 ms after
a transaction taking over 5 ms. This prevents repeated timeouts across the
panel in the same loop. Startup probes and secondary buses retain their normal
behavior. No Serial output or interrupt masking is added by this guard.

MCP `PERF` exposes `i2c_errors`, `i2c_max_us`, `i2c_skipped`; passive loop timing
now separates encoder/input processing, faders/cursor, buttons and touch polling.
Error counts may include startup probes; compare changes over the test interval.
Native tests inject NACKs and short reads into the actual patched driver
(`_debug/tests/test_encoder_failures.py`) and exercise wrapper cooldown/recovery
(`_debug/tests/test_i2c_startup.py`).

### Live AGENT motif editing

The selected source page is the editable motif, highlighted pink. Normal cursor
and CONTROL=PAGE navigation select a different motif without moving playback.
A full editable session copy retains edits on every source page. A separate
three-page grid contains playback buffers 1/2 (displayed as 10/11) and a private
source snapshot on page 3. Main-loop generation and timer playback use scoped
grid pointers; nested timer callbacks restore the interrupted pointer. MIDI
recording explicitly targets the editable grid. Performance buffers never occupy
editable source slots. A source above page 8 uses display dot 9 on 16-column panels.

Per-voice fingerprints detect motif notes, velocities, probabilities, conditions
and pitches. A change withdraws the ready flag before main-loop analysis and
rebuilds the pending page. Mute/unmute also invalidates it; unmute can restore a
voice whose starting automated ceiling was zero because it was muted. The
sequencer still commits only complete pages at the existing boundary. It never
writes generated data into the motif, and its ISR gains no generation work.

Edited voices update the source snapshot and continue through the original
9671a48 evolution and arrangement path. Selecting another source adopts its notes
without disabling variation or marking its absent companion voices as deletions. Explicitly emptied voices are excluded from companion
injection until notes return. Clearing an edited motif does not trigger the
initial empty-page starter. The editable bank, three-page performance grid, fingerprints and per-page deletion
masks fit inside a 32 KiB on-demand workspace bound. Stop/pause restores the original bank and
starting mutes/levels, including after temporary motif edits.


AGENT opens in the generated playback view. A plain FN (touch 5) tap toggles it
with the editable motif; encoder modifiers and touch 4+5 fills consume the tap.
Playback view follows the currently playing buffer, shows every generated voice
at its actual grid position even from SINGLE/simple-note mode, hides the edit
cursor and uses a green timebar. Generated notes are read-only. The clock ring
is blue in playback view and pink in motif view, including late preparation;
the centre retains its amber preparation spinner/green ready check. Selecting
and editing source pages is done in motif view. Viewing never moves playback.


AGENT pitch follows the motif's raw MIDI register. Synth patch OCTV/CENT and
transpose are applied once by playback; no automatic inverse octave correction
is added. Sample voices map grid rows relative to MIDI 60, independent of their
sampler root index. CH11 no longer inflates single notes/dyads into triads.
CH13/14 develop more gently and repeat their phrase over 64 steps, with early
refresh for a source edit or section transition. Drum/form timing stays active.
Plain FN view taps perform no encoder-counter writes or subpattern-release
rewinds; they update only view state and redraw flags.

### PREFS → ADVANCED → MUTES and PREFS → MUTE

Under **PREFS → ADVANCED → MUTES**, encoder 1 (index 0) selects CH1–CH16 in
the custom mute-group mask. Click it to toggle the green ON/red OFF membership. The top line reads USERMUTE; the second line shows CH1–CH16 in white, followed immediately by ON/OFF. The white channel matches the encoder-1 indicator and ring. Smaller panels clip overflow without scrolling.
Channel selection runs in the reverse encoder direction; row-9 dots show the
complete group. Encoder 3 is inactive on this page. The mask retains its existing
EEPROM mapping and CH16-to-internal-bit-0 convention.

Under **PREFS → MUTE**, encoder 3 independently selects global mute timing:
**INST** cuts the currently sounding voice; **NEXT** blocks new notes while
letting current samples and envelopes finish. Individual, solo and full-mute
operations use the same behavior, including manual AGENT mutes. Normal note-off
and release processing continues in NEXT. Pause also uses this setting: INST
begins release immediately; NEXT stops new notes and lets existing samples and
synth gates finish naturally. Delay and reverb tails remain intact in both modes.

The behavior defaults to INST and is saved with DRAW in EEPROM byte 21
(bit 0 = DRAW, bit 1 = NEXT), preserving the existing 60-byte settings format.

Menu labels use the full names on every panel. Smaller displays simply clip text at the matrix edge; labels do not scroll or switch to abbreviations. KIT is unchanged. Setting IDs and stored values retain their existing mappings.

## CPU+MEM dashboard

ETC → CPU+MEM (setting 52) uses encoder 3 to select five measurements. The upper
row shows the full metric name and the lower row its value; narrow panels clip
text without scrolling. The entry and selector index remain compatible with the
former RAM page. Press encoder 4 to reset the audio peak counters.

| Metric | Value |
| --- | --- |
| AUDIO | Audio block pool usage in percent; the peak is shown when more than five percentage points above live usage |
| REVERB | Average configured reverb-send level across the seven reverb-equipped voices, in percent |
| FREE | Unused audio blocks (`BLK`) |
| CPU | Audio-processing interrupt load, in percent; overload values above 100 remain visible |
| RAM1 FREE | Free RAM1 headroom in `KB` (1,024 bytes each), after instruction-bank allocation, static data and the current stack |

RAM1 uses the actual linked data end and stack limit rather than RAM2/PSRAM heap
statistics. See [RAM1 accounting](../contributing/memory#cpumem-dashboard).
Firmware version for this branch is **v3.10**, shown by ETC → INFO and serial status.
