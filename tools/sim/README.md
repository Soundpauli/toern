# TŒRN simulator (standalone)

Early browser emulator of the TŒRN groovebox — concept / feel sketch, not a finished product.

## Hosted site

https://sim.tyng.app serves the Vite **build output** (`dist/`) as static files.

### Local develop

```bash
cd tools/sim
npm install
npm run dev    # http://127.0.0.1:5173
```

Sample / pattern files come from `SD-CARD-CONTENT/` (dev server mounts them at `/sd/`).

### Find MIDI songs

**Import / find MIDI** includes a BitMidi browser: search by artist or title,
sort fetched results by relevance, name or play count, and use **More results**
to fetch another page. **Load** downloads the selected arrangement directly into
the existing MIDI mapping/preview controls. Local file import remains available.
The page stays within the viewport; the two sidebars scroll independently.
Import options are collapsible, and **Send to device** follows both reset controls.
Search and downloads use BitMidi's public HTTPS endpoints with no API key or
server proxy. The sim handles unavailable service, empty searches and invalid
downloads; a new selection cancels the previous download. BitMidi files remain
subject to their respective rights; the catalog is not bundled or mirrored.

Run `node _debug/tests/test_sim_bitmidi.mjs` from the repo root for the client checks.

### Studio kits S1–S5

Choose **Patterns + kits → Load demo pattern** to load an eight-bar score
and its matching kit. The kit buttons change sounds while keeping the score.
The **S1–S5 for SD card** download includes the patterns and WAVs.

| Kit | KIT and DAT slot | Demo | BPM |
| --- | --- | --- | --- |
| S1 Voltage | 11 | House | 126 |
| S2 Velvet | 12 | Hip-hop | 91 |
| S3 Slipstream | 13 | Drum & Bass | 174 |
| S4 Prism | 14 | Techno | 136 |
| S5 Tide | 15 | Ambient | 76 |

Back up the SD card and check that slots 11–15 are free in both directories.
Merge the two folders into the card root. Load the pattern in DAT with
sound settings enabled, then select the matching KIT with encoder 4 and
press encoder 1. All kits use kick, snare/clap, closed hat, open hat,
percussion, C2 bass, C4 keys and a C-rooted chord or pad in that order.
The home row plays each sample at its original pitch.

Run `python3 tools/sim/scripts/studio.py` with NumPy and SciPy to regenerate
the sounds. Run `node _debug/tests/test_sim_studio.mjs` from the repository
root to check the SD export, optionally passing a downloaded ZIP path.

### MIDI sample kit — KIT 3

Open **KIT**, turn **encoder 4** to **3**, then press **encoder 1** to load.
The kit works with the MIDI importer's existing drum and melodic roles:

| Voice | WAV | Sound |
| --- | --- | --- |
| CH1 | `3/1.wav` | Tight hybrid kick |
| CH2 | `3/2.wav` | Body/snare-wire snare |
| CH3 | `3/3.wav` | Short closed hi-hat |
| CH4 | `3/4.wav` | Layered clap |
| CH5 | `3/5.wav` | Mid tom / percussion fallback |
| CH6 | `3/6.wav` | Rounded synth bass |
| CH7 | `3/7.wav` | FM electric piano / pluck |
| CH8 | `3/8.wav` | Choir/string-style pad |

All eight files are original synthesized mono PCM WAVs, 44.1 kHz / 16 bit,
with balanced peaks and faded boundaries. CH6–8 are tuned to **MIDI 60 (C4)**,
the simulator's sample root. Regenerate deterministically with
`python3 tools/sim/scripts/prepare-midi-kit.py` from the repo root (requires NumPy).
The files are included by both the dev server and production build.

This is a practical fixed kit, not a General MIDI soundfont. Cymbals share the
hat voice; miscellaneous percussion shares the tom. Sample voices are monophonic
and finite (bass 2.5 s, keys 3 s, pad 4 s at C4, shorter when pitched up).
MIDI import also uses CH11/13/14 synths and leaves the selected kit unchanged.
For arrangements with many parts, choose which tracks to keep in the mapping UI.
For example, the inspected *Man in the Mirror* karaoke reference has 13 sounding
parts at 99 BPM, including duplicated bass, guitars, electric piano and choir;
it cannot preserve every part independently in this voice layout.

### Build

```bash
npm run build   # writes dist/ (+ copies SD-CARD-CONTENT → dist/sd/)
```

### Deploy to `/var/www/sim.tyng.app`

```bash
npm run build
rsync -avz --delete \
  dist/ \
  root@tyng.app:/var/www/sim.tyng.app/
```

Apache **DocumentRoot** (same pattern as sdtool):

```apache
<VirtualHost *:80>
    ServerName sim.tyng.app
    DocumentRoot /var/www/sim.tyng.app
    <Directory /var/www/sim.tyng.app>
        Options -Indexes +FollowSymLinks
        AllowOverride None
        Require all granted
        DirectoryIndex index.html
    </Directory>
</VirtualHost>
```

Then `certbot --apache -d sim.tyng.app` for HTTPS.

## Launchpad mixer (Web MIDI)

Plug in a Novation Launchpad (Mini MK3 / X / Pro MK3 preferred) and allow MIDI
when the browser asks. The sim switches it toward programmer layout and uses the
8×8 grid as a mixer for voices **1–8**:

| Rows (1 = bottom) | Action |
| --- | --- |
| 1 | Mute / unmute (below the volume meter) |
| 2–6 | Channel volume steps `0 / 4 / 8 / 12 / 16` (lit as a meter) |
| 7 | Solo that voice (press again to leave solo) |
| 8 | Select `currentVoice` |

Pads are claimed so they do not paint MIDI notes into the grid. Connection
status appears under the left sidebar status line. On the hardware, the same
map runs over Teensy USB-host (`TOERN_LAUNCHPAD_HOST`, see
`platformio/apps/launchpad/toern_app_launchpad.ino`) when a Launchpad is plugged into the soldered
host port.

```bash
node _debug/tests/test_sim_launchpad.mjs
```

## Current controls and features

All **five touch pads** are available on the panel in desktop/mobile layouts and through **E P . X M** (touch 1–5). T4 auditions the current voice and toggles the cursor note when DRAW is stopped. T5 holds FN (turn encoder 1 for sample direction). In KITTY they play voices 1–5. During playback, T4+T5 queues a fill for the next page; requests for several voices accumulate independently, run for two pages, and finish with a velocity-127 drop. The FILL confirmation uses the requesting voice's color for one second.

Open **Faders · voices 1–8** for controls that remain active in menus and solo; their positions override restored mute snapshots. Sample filters include TIME (11/OFF), DLAY and bipolar V gain (−16 silence / 0 unity / +16 double). Pause releases voices and preserves effect tails. Synths expose all 13 INST choices and per-voice PSET slots (1–99). MIDI menus use SYC>/SYC<, PQ-I/PQ-O and a red `--` for inactive SYNC offsets. Browser audio and hardware indicators approximate the Teensy. MIDI uses Web MIDI ports and the external clock advances the sequencer every six MIDI clock pulses.

Browser pattern snapshots store notes, filters, channel volumes and BPM in the v3.10 namespace. Waveforms use the device’s native 0–16 slider values. The Send to device and Get from device buttons exchange notes and tempo. Loading a current pattern file through Transfer patterns also reads its saved sound settings.

```bash
# From the repository root:
node _debug/tests/test_sim_performance.mjs
node _debug/tests/test_sim_audio.mjs
node _debug/tests/test_menu_navigation.mjs
```

See [`docs/devdocs/docs/tools/simulator.md`](../../docs/devdocs/docs/tools/simulator.md) for the feature/approximation contract, input mapping and source ownership.


### USB MIDI and subpatterns

Choose a port under **USB MIDI output** in the sidebar. In **MIDI → SEND**, select
clock, notes, or both. **MIDI → TRANSPORT** controls sending or receiving Start
and Stop. Set **BPM** to **EXT** to follow incoming USB MIDI clock. The browser
uses the MIDI ports exposed by the operating system.

Enable **PREFS → SUB-PATT** for A–H banks. In DRAW, hold **M** (FN), turn encoder
2 (**R/T**) to choose the bank and encoder 3 (**U/I**) to choose the page.
Release **M** to switch. During playback a bank change waits for the current
cycle or page boundary, according to P-MODE. Pattern slots and autosave keep the
whole family. A multi-bank MIDI import populates the family and enables SUB-PATT.

## Firmware source

The simulator targets the default `teensy41` profile. The build reads the version,
menu labels and delay divisions from `platformio/`. Browser storage and the bundled
card use the current pattern formats. The previous MCP capture remains available
under `_debug/analysis/` for historical comparison.

Looper builds the firmware app, recorder and stretch engine as WebAssembly. The
browser supplies audio input, output and IndexedDB storage. To rebuild the checked-in
module after a firmware change, activate Emscripten 4.0.22 and run
`sh scripts/build-looper.sh` from `tools/sim`. The main sequencer and its Web Audio
graph still use the simulator implementation.


### AGEN musical refinement

AGEN now uses one buildup call/answer pair, then drops immediately: two bars on
16 steps, four bars on 32 steps. CH2 supplies the rising roll and CH3 stays steady.
An audible bass/harmonic/kick foundation is retained; hats-only or muted-body
sources skip unsupported buildups and breaks. Three-tone CH11 chords change
voicing while retaining valid diatonic tones, including off-grid source onsets.
Generation retains motif registers and applies the same patch tuning once.
Run `python3 _debug/tests/test_autogen.py`,
`python3 _debug/tests/test_autogen_visual_music.py`, and
`node _debug/tests/test_sim_autogen.mjs` for those regressions.

AGEN displays a persistent 5×5 clock at the top right: blue/pink playback-progress
arc, amber preparation spinner, and a steady green ready check. The former
blinking pass count is removed. Device and simulator share the pixel policy.

AGEN keeps the selected source page editable and pink. Playback uses separate
workspace pages displayed as virtual slots 10/11. Motif changes automatically
update the source for subsequent variations. All voices continue through the
normal melodic/drum/section development; no edited voice is frozen. Deleted
voices and an explicitly cleared motif remain silent; stopping restores the
original bank. Normal cursor navigation and CTRL=PAGE select another source motif without
redirecting playback. Source edits survive navigation for the session.


AGEN opens in the generated playback view. A plain FN (touch 5) tap toggles it
with the editable motif; encoder modifiers and touch 4+5 fills consume the tap.
Playback view follows the currently playing buffer, shows every generated voice
at its actual grid position even from SINGLE/simple-note mode, hides the edit
cursor and uses a green timebar. Generated notes are read-only. The clock ring
is blue in playback view and pink in motif view, including late preparation;
the centre retains its amber preparation spinner/green ready check. Selecting
and editing source pages is done in motif view. Viewing never moves playback.


AGEN pitch follows the motif's raw MIDI register. Synth patch OCTV/CENT and
transpose are applied once by playback; no automatic inverse octave correction
is added. Sample voices map grid rows relative to MIDI 60, independent of their
sampler root index. CH11 no longer inflates single notes/dyads into triads.
CH13/14 develop more gently and repeat their phrase over 64 steps, with early
refresh for a source edit or section transition. Drum/form timing stays active.
Plain FN view taps perform no encoder-counter writes or subpattern-release
rewinds; they update only view state and redraw flags.
