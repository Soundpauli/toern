# Firmware → SIM: full 1:1 port audit and implementation plan

Date: 2026-12-03. Status: **planning only; no implementation authorized or performed by this audit**.

## 1. Target and scope

The goal is a complete firmware port to the browser simulator: the same inputs, starting state, samples and elapsed logical time must produce the same state transitions, notes, sound parameters, display pixels, indicators, outgoing events and saved data. Matching menu names or making similar sounds is insufficient.

The source of truth for this plan is the **current local firmware working tree**, based on commit `21e883924e70b3185faab34535f82f5d79a0ae9d`, whose `VERSION` is `v3.03e`. The working tree includes the preceding PAGE:VOL gradient fix. That change must be included in the eventual port even though it is not in the base commit. Existing unrelated working-tree edits are outside this task.

Default target profile: `platformio/platformio.ini` → `teensy41`: 816 MHz, USB MIDI/Audio/Serial, Launchpad host enabled, MCP disabled, Treeverb quality 0. Additional profiles must be represented explicitly: `teensy41-mcp` uses different Launchpad/MCP and reverb settings; `teensy41-modulr` enables the external panel. Do not mix their behavior into an undocumented hybrid. Test the supported 16×16 and 32×16 layouts, including LED orientation variants.

The old v3.03b device capture remains historical evidence, not the authority over newer firmware. Current docs explicitly favor that capture for an earlier simulator revision; that policy must change for this project.

### What 1:1 means

| Layer | Required equality |
| --- | --- |
| Controls | Encoder increments, bounds, inversion, physical-to-logical mapping, short/long/release events, simultaneous pads, FN consumption and release behavior |
| State | Notes and metadata, bank and page identity, voice settings, mutes, transport, modes, loaded/browsed identity and persistence |
| Time | Identical transition order and logical deadlines under an injected clock; no reliance on animation-frame frequency for musical decisions |
| UI | Exact logical RGB framebuffer and encoder/peripheral LED state at matched times, dimensions and settings |
| Music | Identical trigger/stop events, pitch, velocity, probability, conditions, voice allocation, fills and generated material under matched random input |
| Audio | Firmware DSP and graph semantics, including effects, envelopes, voice stealing, gain, routing, limiter and tails |
| Files | Firmware-compatible pattern, kit, preset and settings data; matching validation, save/load, recovery and failure behavior |
| I/O | Identical MIDI/serial messages and virtual GPIO/peripheral events; physical bridges where browser capabilities permit |

Browser device permissions, host audio latency, screen optics, physical battery readings, electrical edges and CPU/RAM telemetry cannot literally equal a Teensy. These require explicit adapters and simulated inputs, not removal of firmware behavior. Compare digital audio before codec/DAC/host output. Keep separate findings for deterministic DSP parity and measured physical playback latency/noise. A simulated battery can drive the same firmware UI logic without claiming to measure real battery voltage.

No existing feature is removed from scope because it is currently described as a browser approximation. Any unavoidable physical difference must be visible in the final parity contract and tests.

## 2. Audit method and limits

Inspected firmware tabs, shared C++ headers, build profile, simulator state/render/audio/storage/transfer modules, simulator documentation and selected regression tests. Ran the checks in section 5. This is a source-backed architecture and feature audit, not a proof of every branch or a new on-device capture.

Evidence levels used below:

- **Confirmed gap**: directly different or absent in inspected source.
- **Partial**: feature exists, but an identified layer differs or only a subset is implemented.
- **Covered subset**: the named regression passed; this does not certify the entire subsystem.
- **Verify**: a complete differential comparison is still required; no absence is asserted.

No live hardware sessions, device writes, new device capture, rendered browser UI inspection or PCM hardware comparison were performed. No parity percentage is claimed. Passing SIM-only tests proves its tested contract, which can itself lag the firmware.

## 3. Current architecture and source ownership

The SIM executes a separate JavaScript model, not firmware C++. Its core is approximately 3,488 lines in `device.js`, 1,602 in `screens.js`, 516 in `audio/engine.js`, plus generation, pitch, import and protocol modules. Firmware behavior is distributed across approximately 49,000 lines of `.ino` tabs plus C++ sources, headers and patched dependencies. These counts describe the maintenance split, not feature completeness.

| Firmware authority | Existing SIM counterpart | Port concern |
| --- | --- | --- |
| `platformio/toern.ino` | `tools/sim/src/firmware/device.js` | Global state, main loop, audio graph, transport, sequencing, inputs, startup |
| `toern_menu.ino` | `device.js`, `screens.js`, `const.js` | Menu hierarchy, handlers, focus, ranges, persistence and reset |
| `toern_ui.ino`, `toern_leds.ino`, `colors.h` | `screens.js`, `matrix.js`, `icons.js`, `font.js` | Coordinate/orientation transforms, FastLED arithmetic, overlays and animations |
| `toern_filter.ino`, `toern_filterUI.ino`, `toern_parameters.ino` | `const.js`, `instruments.js`, `device.js`, `engine.js` | Defaults, parameter scaling and downstream audio application |
| `toern_synths.ino`, tuning paths in `toern.ino` | `synthPitch.js`, `synthArp.js`, `engine.js` | Pitch subset is tested; synthesis graph remains different |
| `toern_sample.ino`, `toern_wsola.cpp`, `src/toern_wsola.h`, `src/resamplerReader.h` | `engine.js`, sample browser in `device.js` | Playback, interpolation, sample windows, stretch, recording and preview |
| `toern_midi.ino`, `src/toern_midi_clock.h`, `src/toern_midi_pitch.h` | MIDI handlers in `device.js`, `pitch.js`, `synthArp.js` | Incoming/outgoing event and clock parity |
| `toern_fn.ino`, `toern_touchy.ino`, `toern_touch_input.ino` | `device.js`, DOM input binding in `main.js` | Hardware event state machines and external-panel profiles |
| `toern_pattern_slots.ino`, `src/toern_pattern_slots.h` | SUBP flag in `device.js`; importer banks in `main.js` | Resident bank state and FN selector missing from normal SIM workflow |
| `toern_fileoperations.ino`, `src/toern_pattern_io.h`, `src/pattern_transaction.h` | JSON snapshots in `device.js`, `patternFile.js`, `library.js` | Full binary settings, transactional storage and recovery |
| `src/toern_kit_*.h`, sample/file helpers | `library.js`, KIT operations in `device.js` | Writable card, source metadata, PCM save and cancellation |
| `toern_helpers.ino`, `src/toern_autogen*.h` | `random.js`, `autogen.js`, `genres.js` | Algorithms, RNG, arithmetic and lifecycle must be differentially checked |
| `toern_sd_serial.ino`, `toern_settings_serial.ino` | `sdSerial.js` and browser UI | A client talking to hardware is not an emulated firmware server |
| `apps/launchpad/toern_launchpad.cpp` | `launchpad.js`, device mixer/grid API | Profiles, event ownership and feedback |
| `toern_remote*.ino`, `src/toern_remote_input.h` | No equivalent firmware remote server established by this audit | MCP-profile API and observability need an adapter |
| `src/effect_treeverb.*`, `src/effect_delay_ext.*`, `src/toern_mix_limiter.h`, `src/toern_legacy_filter.h` | Web Audio nodes in `engine.js` | DSP implementation and graph differ |
| `src/toern_i2c_health.h`, `toern_i2c.cpp`, `src/toern_psram_mpu.cpp` | No physical hardware equivalent | Simulated device state/failure interfaces; no fabricated live metrics |

Paths in this table are relative to the repository; firmware filenames without a prefix are under `platformio/`. Existing SIM shell, accessibility controls, MIDI import/BitMidi and physical-device transfer tools can remain browser features, but should use the same emulated device core rather than introduce alternate instrument rules.

## 4. Gap register

### G01 — Firmware version, fixtures and metadata drift — P0, confirmed

The checked-in `_debug/fixtures/device-pages-v3.03b.json.gz` is older than current v3.03e firmware. Its comparator currently fails on 13 frames; see section 5. Some documentation is stale too: the SIM docs describe neutral mono defaults as an exception, while current `emptyFilt()` sets CH13 CENT=0 and CH14 CENT=8, matching the inspected firmware-oriented defaults. Do not implement an already-resolved default change from prose alone.

Plan: pin source commit plus dirty-file hashes, profile, dependency patches, card image, EEPROM and RNG state in every fixture. Build a current oracle and classify every historical mismatch as expected firmware evolution, wrong setup or a real SIM defect. Preserve historical fixtures instead of overwriting failures blindly.

Acceptance: every comparison reports its firmware identity and input configuration; no unversioned fixture can silently define current parity.

### G02 — VOL → DRV missing — P1, confirmed

Firmware `volPages` includes MAIN, GAIN, LOUT, **DRV**, PREV, SPKR. SIM `screens.js` exposes MAIN, GAIN, LOUT, PREV, SPKR. Firmware setting 66 provides 0…6 dB, stores `outputDriveDb`, uses a gain table in `outputDriveGain()` and feeds the limiter/output route. There is no matching SIM state/audio control in the inspected implementation.

Plan: port navigation slot, render, rings, turn/click behavior, EEPROM default/validation/reset and DSP placement together. Avoid shifting legacy browser preferences accidentally.

Acceptance: 0…6 round-trip through persistence; matching framebuffer/focus and digital gain/limiter results for every value. A menu-only addition does not close this gap.

### G03 — PAGE:VOL overlay differs — P1, confirmed

Current firmware `drawCtrlVolumeOverlay()` maps row 1…16 to hue 96…0: green at low volume, red at maximum. SIM `screens.js` still maps `y/16` to hue 0…96 and hard-codes columns `[12,13]`. Its value mapping also uses different endpoints. Firmware derives columns through `getIndicatorXPositions(2, ...)`.

Plan: port the exact gradient, integer conversion, brightness, indicator coordinates, lifespan and composition order. Retain the muted red-dot behavior if it remains in firmware.

Acceptance: compare volume 0…16 on every layout/orientation, stopped/playing and overlapping cursor/feedback states. Maximum must be red.

### G04 — Sample SUST=0 rejected — P1, confirmed

Firmware `src/toern_envelope_curve.h::sustainSliderMin()` allows 0 for sample voices 1–8 and floors synth sustain at 1. SIM `const.js` shares ADSR definitions with `min: 1`; `emptyFilt()` and `device.js::applyFilt()` also clamp sustain to at least 1. A current passing navigation regression still asserts the older floor-of-one contract.

Plan: port per-voice minima across metadata, editing, load validation, reset, renderer, preset/snapshot migration and envelope behavior. Update the stale expectation based on the firmware rule, not merely to make the suite green.

Acceptance: sample sustain zero closes a decaying hit, synth held notes retain their intended floor, and all stored values round-trip without unwanted clamping.

### G05 — SUBP preference exists without resident bank workflow — P1, confirmed

SIM persists `subpatternsEnabled` and renders SETT → SUBP. However, its FN turn branch handles sample direction on encoder 1 and returns for other encoders. Firmware `toern_fn.ino::dispatchFnTurn()` handles FN+encoder 2 bank selection and FN+encoder 3 page selection, plus release latching and commit/cancellation. The SIM's MIDI importer can preview multiple arrays and send banks to hardware; that is separate from running the firmware bank selector inside SIM.

Plan: port A–H family state, primary A identity, loaded/preview/play/edit bank distinction, dirty state, bank/page selector rendering, FN release and cancellation, deletion/empty-bank rules, background writer and reload. Derive exact supported slots from current firmware; do not infer them from old comments or the importer's A–E UI.

Acceptance: the same FN gesture trace switches the same bank/page at the same logical moment, never changes CTRL volume accidentally, and preserves each bank after save, reload, interruption and source editing.

### G06 — Full pattern/settings fidelity — P1, partial

Firmware `Device` includes BPM/file/pack, sample selection and source paths, parameter/filter/synth settings, mute and channel volume arrays, global/page mutes, SP0 flags and 64 song positions. SIM browser snapshots are JSON version 3 and intentionally omit parts of device state; recordings/sample buffers and presets are separate. `patternFile.js` writes a **64-byte placeholder sound-settings tail** unless given existing bytes. `decodePatternFile()` preserves opaque tail bytes but does not apply the full Device state; `library.js::parsePattern()` reads only the four-byte grid records. This is not a full native pattern port.

Plan: define a field-by-field state mapping and explicit firmware ABI codec. Preserve actual byte widths/alignment/endian behavior, marker placement, TPIT and TSUB extensions and legacy formats. Distinguish current-pattern RAM images from on-card pattern files. Never fabricate a small settings blob as a full native save.

Acceptance: firmware→SIM→firmware round trips reproduce all musical/settings fields and supported legacy semantics; malformed/truncated files fail or normalize exactly as firmware does. Unknown extension preservation must be defined and tested.

### G07 — Virtual SD and transactional file operations — P1, partial

SIM `library.js` reads a Vite-generated static catalog and still has root kit paths such as `N/voice.wav` and KIT 1 special mappings. Firmware's current layout uses `kits/N/`, `patterns/N/N.txt`, companion banks, presets and settings backup, with explicit legacy fallbacks. JSON storage is not the same card filesystem. A Web Serial client connected to hardware does not emulate SIM storage.

Plan: provide a writable persistent virtual SD with file bytes, directory/listing semantics, existence/identity and injected failures; implement current layout plus firmware legacy behavior. Port cooperative `.tmp`/`.bak` validation and recovery, autosave cooldown/success rules and card failure handling. Keep live-device transfer separate from local emulated card access.

Acceptance: the same card image and operation trace yield matching directory contents and recoverable state, including empty saves, confirmed deletion, full card, failed reads/writes and boot recovery. Save feedback appears only for actual successful saves.

### G08 — KIT save/load/source identity and preset files — P1, partial

Firmware kit writers stage all eight current PCM samples, validate CRC, install with backup/rollback and store optional `tsrc` source-path metadata. Background save has recording/sample-replacement cancellation rules. SIM uses static URLs, scratch samples and local preset JSON; PSET controls are present but do not write firmware `.pset` files.

Plan: port the kit transaction and source identity, current PCM rather than preview-row identity, custom KIT 0/SP0, browsing restoration, preset serialization, per-voice slots and reset/delete semantics. No unrelated sample substitution in strict parity mode.

Acceptance: byte-compatible WAV/preset artifacts, matching selected-versus-loaded marks, error/cancel handling and restored source directory/file. Include recordings with no source path and legacy kits without metadata.

### G09 — Synth DSP is a different implementation — P1, confirmed

SIM uses `OscillatorNode` recipes and four browser waveform types. Its `wavOpts()` reduces native WAVE 0…16 to four categories. CH11 frequency math has strong regression coverage, but its hardware three-oscillator/FM-style recipes, envelopes, modulation and finite voice behavior are not reproduced by those browser nodes. CH13/14 render two oscillators but remain a different DSP graph. LFO is browser filter-frequency modulation.

Plan: port firmware oscillator and modulation code, waveform selection, instrument tables, three CH11 slots/voice allocation, retrigger/held-note behavior, oscillator phase and envelope/filter recipes. Include patched Teensy Audio dependencies in the reference, not only `.ino` files.

Acceptance: all 13 CH11 instruments and CH13/14 match event allocation and offline digital PCM tests across parameter extremes, held MIDI, same-step chords, voice stealing and note-off. Pitch tests remain necessary but do not certify timbre.

### G10 — Sample engine, envelopes and stretch differ — P1, confirmed/partial

Firmware uses three sample-poly slots, root/rate mapping, interpolation, native window/reverse behavior and WSOLA. SIM uses `AudioBufferSourceNode`, a global `MAX_VOICES=40`, separate sample allocation logic and a 30 ms granular overlap-add stretch implementation. Envelope ramps and stopping are Web Audio approximations. Default generated fallback drums include unseeded noise.

Plan: port native PCM loading/limits/conversion, sample clock and window rounding, trim/reverse order, interpolation, three-slot claim/steal/release logic, live envelope updates and WSOLA. Use the same WAV bytes and exact native sample rate. Separate missing-file behavior from optional browser demo sounds.

Acceptance: deterministic PCM and event tests for short/empty/long samples, stereo/mono handling, reverse trims, every TIME value, simultaneous triggers, MIDI holds, parameter edits mid-hit, stop/mute modes and exhausted slots.

### G11 — Mix, effects, output routing and gain taper differ — P1, confirmed

SIM reverb is a shared comb network, while firmware has specific per-voice Treeverb routing and quality profiles. Native delay, bitcrusher, filter/bypass and limiter behavior are different implementations. SIM `setBus()` applies a linear MAIN scale; firmware uses its codec-style digital taper and preview taper. SIM stereo `mix()` pans voices into groups or alternating positions; firmware 2-CH defines normal, main-left/preview-right, or voices 1–4 left / 5–8 right with preview muted. These are behavior differences, not just unavailable physical outputs.

Plan: port the graph and exact parameter maps, summing order, gain14/gain58/synth/all, preview/USBP, line/headphone/speaker logical buses, HFC, DRV, limiter lookahead/recovery and tails. Emit separate logical output buffers even if the host can physically play only one selected stereo pair.

Acceptance: impulse, tone, silence, clipping, cancellation and tail captures match each logical bus; test all stereo modes and mute/solo/fader interactions. No browser gain node should stand in for a nonlinear firmware taper without proof.

### G12 — Sequencer/clock scheduling remains independently modeled — P1, partial/verify

SIM advances in a requestAnimationFrame-driven tick using an audio lookahead window. Analog EXT is currently a synthetic pulse generator derived from SIM BPM. Firmware uses its play timer, MIDI/analog clock paths and input filtering. Existing tests cover fills, signed SYNC, VMOD SINGLE LOOP and some transitions, but do not compare complete event traces for the whole engine.

Plan: run sequencing from one deterministic device clock, independent of display refresh. Port start/continue/stop, internal/external clock ownership, drift/timeout, PPQN divisors, polarity, hold-off, negative SYNC path contribution, page/voice loops, PMOD, SONG, pause, condition counters and probability RNG. Explicitly model timer overflow and input ordering where observable.

Acceptance: identical timestamped note/control traces over long simulated runs, tempo changes, clock stalls/bursts and mode changes. Browser tab throttling must not redefine device semantics. Physical jitter is measured separately.

### G13 — MIDI output and peripheral event parity incomplete — P1, partial

SIM has Web MIDI input/arp routing and Launchpad support. The inspected device MIDI path does not generate a firmware-equivalent outgoing MIDI Clock stream; PQ-I/PQ-O and sidechain outputs are modeled indicators rather than complete hardware I/O. DIN, USB device and USB host are distinct firmware routes, not one browser input list.

Plan: port note/clock/transport output, routing/filtering, CC/pitch handling where firmware supports it, input ownership, velocity-zero note-off, all-notes-off and arp state. Add virtual ports and GPIO pulse traces with optional real bridges. Compare Launchpad messages, programmer-mode selection, LED feedback, mixer/grid ownership and hotplug behavior to `apps/launchpad/toern_launchpad.cpp`.

Acceptance: exact byte/event streams on each logical interface, including start/stop order, disabled routes, loop prevention, disconnect/reconnect and conflict between controllers. No physical MIDI device is required to run the core regression suite.

### G14 — Inputs, NeoSliders and panel profiles — P1, partial

Five touch pads and FN button namespaces exist and many interactions are tested. The browser faders for voices 1–8 are not the same device as the firmware's four NeoSliders for voices 1–4, whose code models velocity scaling, mute/full dead zones, latching, Launchpad override and transient overlays. Firmware also supports grounded external A–D buttons and a profile-dependent touch path.

Plan: separate panel input adapters from core input state. Port debounce, touch calibration/threshold effects as injected sensor values, long-press thresholds, encoder step mode/counter restoration, hold-turn-click suppression, fills, recording chords, child lock, ordered gestures and NeoSlider ownership rules. Keep optional browser convenience faders outside strict hardware interaction tests.

Acceptance: event traces around every hold threshold and release order, simultaneous touches, external C+D fills, direction changes, NeoSlider dead zones and controller takeover yield matching state, display and sound behavior.

### G15 — Recording and input monitoring — P1, partial

SIM captures browser microphone input through a ScriptProcessor path and supports recording/fast-record workflows. Firmware receives codec/USB/line/mic data with native sample formats, gain, HPF, monitor modes, buffers/limits, trigger sensitivity and card/PCM persistence. MIC/L-IN labels alone cannot implement codec input gain.

Plan: feed deterministic audio input blocks into the port; implement the firmware recording state machine, sensitivity/count-in/continuous/fixed/click triggers, channel clear, TOUCHY capture, monitor routing, trim/end capture, save and cancel. Map real browser microphone capture onto that interface with explicit resampling and permission lifecycle.

Acceptance: identical PCM length/content, trigger times, note placement and resulting files for canned input signals, all record modes, buffer exhaustion and input denial/disconnect. Monitor state must not create unintended feedback.

### G16 — AUTO/AGEN/randomness — P1, partial/verify

SIM has substantial AUTO/AGEN logic and passing section/motif tests, but algorithms remain duplicated across `random.js`, `autogen.js`, firmware helpers and `src/toern_autogen*.h`. Generation seeds use `Math.random()` in SIM. Similar musical output or a fixed hand-picked motif does not prove that equal seeds, integer overflow and branch ordering agree across implementations.

Plan: port/shared-compile generation helpers and inject a firmware-compatible random source, including draw order. Compare AUTO source bounds/additional pages, role assignment, section form, deleted/silent motif handling, register retention, source edits, preparation deadlines, buffers 10/11, assignment UI, FN view taps and stop restoration. Preserve all supported scale/motion/density/role controls from current firmware.

Acceptance: seed-indexed generated grids, metadata, automation, source persistence and all phase transitions match over many motif classes and both layouts; rendering uses identical logical preparation state.

### G17 — UI completeness, animations and feedback — P1/P2, partial

Historical frames cover a valuable subset, not every dynamic state. Current storage progress/result visuals, NeoSlider overlay, DRV, bank selector, current filter ranges, status screens, boot/DEMO/PONG/FIRE/EYES, record meters, rings, priority and timing need a new current-firmware baseline. FastLED HSV, brightness and integer rounding must be compared before CSS/display scaling. RAM/battery/I2C pages must reflect the selected virtual-hardware inputs.

Plan: drive rendering from core state and time, ideally reusing portable firmware draw routines. Inventory every draw function and overlay with triggering/expiry/priority rules. Cover both widths and all orientation variants, clipping and colors, not only menu screenshots.

Acceptance: exact logical frames/rings for the full input scenario catalog and animations at selected times, plus DOM tests for click/touch/mobile mapping and accessibility. Do not use subjective screenshot similarity as the parity gate.

### G18 — Boot, defaults, reset and failure/recovery — P1, partial/verify

SIM has browser preferences, migrations and reset actions, including a deliberate startup VMOD override. Firmware has EEPROM byte validation, settings backup, card migrations, startup kit/pattern recovery and hardware initialization/failure states. Initial BPM differs between the visible declarations (SIM 120, firmware SMP 100), but final boot behavior depends on loaded state; this is a boot test candidate, not a proven audible mismatch. Likewise, all SIM startup exceptions must be compared to firmware startup before retaining them.

Plan: enumerate every EEPROM/default/reset rule and volatile/persistent field, run clean/corrupt/legacy/recovered boots, define virtual hardware health and resource limits, and emulate user-visible failure outcomes. Never report host memory as firmware RAM availability.

Acceptance: deterministic post-boot state and reset effects match for each supported profile/card/preferences fixture, including invalid values, no card, missing samples and failed autosave. Repeated resets are idempotent where firmware makes them so.

### G19 — Serial/settings/remote interfaces — P2, partial/verify

`sdSerial.js` is the SIM's client for a physical instrument. Firmware contains the card server, RAM pattern transfer, settings transport and profile-dependent MCP remote APIs. A 1:1 emulated device also needs those device-side semantics; a bridge to the real instrument alone does not provide them.

Plan: expose virtual firmware transports over a testable in-process byte/message API. Implement protocol greetings/capabilities, CRC, ACK blocks, timeouts, command validation, all-screen availability, operation cancellation, busy/error states and profile-dependent remote input/state/pixels. Reuse SDTool/setup-tool clients as integration consumers where possible. Real Web Serial acquisition remains a host adapter and can have browser-required first-use permission.

Acceptance: the same clients can exercise virtual and physical devices with matching supported commands and responses; corrupted/partial messages cannot partially overwrite the emulated pattern. Fix the A–E versus A–H regression contract after verifying current firmware, not by narrowing the client to satisfy a stale test.

## 5. Checks actually run

Environment: Node `v22.23.4`. The old capture runner first failed because it assigns `globalThis.navigator`, which is getter-only in this Node configuration. Re-ran JavaScript checks with `NODE_OPTIONS=--no-experimental-global-navigator`; no test files were changed. This compatibility setup belongs in the future reproducible test runner.

| Check | Result and evidential limit |
| --- | --- |
| `node _debug/analysis/compare_sim_device.mjs` | **FAIL:** 13/205 historical RGB frames differ, totaling 398 differing pixels. 192 frames match. This compares against v3.03b, not current live firmware. |
| `node _debug/tests/test_menu_navigation.mjs` | PASS, including many controls, defaults, persistence, SWAP, mutes, FN, recording/UI and AGEN behavior. Its coverage does not include current DRV and retains some older expectations. |
| `node _debug/tests/test_sim_audio.mjs` | PASS for mocked Web Audio graph/control calls, release and bypass behavior. No rendered PCM comparison. |
| `node _debug/tests/test_sim_performance.mjs` | PASS for fills/SYNC/filter schema/defaults and other tested performance rules. |
| `node _debug/tests/test_sim_synth_arp.mjs` | PASS for tested oscillator-frequency calls, held-note routing and arp timing/state. |
| `node _debug/tests/test_sim_autogen.mjs` | PASS for tested sections, boundaries, motif/source restoration, music and views. |
| `node _debug/tests/test_sim_launchpad.mjs` | PASS for tested Launchpad behavior. |
| `node _debug/tests/test_sim_midi_import.mjs` | PASS for tested file parsing, quantization and pitch import. |
| `node _debug/tests/test_midi_song_transfer.mjs` | **FAIL:** test rejects bank F as invalid, while client regex accepts A–H and reaches mocked server `ERR UNKNOWN`. Initial framing/order checks preceding that assertion execute successfully; the overall test fails. |
| `python3 _debug/tests/test_sim_pitch_parity.py` | PASS: **8,965** cases against compiled firmware pitch calculations, within its explicit numeric tolerance. This is strong evidence for that calculation subset. |
| `node _debug/tests/test_vmod_single_loop.mjs` | PASS for focused-voice LOOP behavior in SINGLE+VMOD. |
| `node _debug/tests/test_agen_mono_phrases.mjs` | PASS for tested CH13/14 phrases and CH11 source polyphony. |
| `node _debug/tests/test_sim_bitmidi.mjs` | PASS for mocked catalog/search/download behavior; browser-only integration feature. |

Historical RGB mismatch detail:

| Frame | Different pixels |
| --- | ---: |
| SETT/MUTE | 85 |
| MODE/AGEN | 71 |
| ETC/INFO | 6 |
| FILTER/1/4, FILTER/2/4, FILTER/3/4 | 27 each |
| FILTER/4/1 | 10 |
| FILTER/4/4 | 27 |
| FILTER/5/1 | 10 |
| FILTER/5/4, FILTER/6/4, FILTER/7/4, FILTER/8/4 | 27 each |

The comparator generated `/tmp/toern-parity-diff.json` for this run; that temporary diagnostic is not a durable fixture. Differences must be triaged against current firmware and matched setup before attributing blame. The historical test excludes file operations, recording, generation/reset actions and full audio equality.

No firmware rebuild, physical flash, deployment, full C++ suite, live browser rendering or on-device capture was required or performed for this planning task.

## 6. Complete behavioral inventory to close

Use this inventory as the acceptance ledger. “Present” means reachable in current SIM source; every item still needs the contract in section 1 before it can be marked 1:1.

### Menus and browsers

| Group | Firmware inventory | Current SIM status |
| --- | --- | --- |
| Root | PATT, KIT, SMP/PSET, BPM, VOL, SETT, REC, MIDI, MODE, ETC | Present; verify return paths, voice-dependent labels and input ownership |
| VOL | MAIN, GAIN, LOUT, DRV, PREV, SPKR | DRV absent; bus behavior partial |
| SETT | VIEW, CTRL, DRAW, MUTE, SWAP, SUBP | Present; SUBP bank workflow absent; gesture/persistence equality incomplete |
| REC settings | INPT, MIC, HPF, L-IN, TRIG, CLR | Present; actual capture/input behavior partial |
| MIDI | CH, TRAN, SEND, RCVE, FOLD, SYNC, PQ-I, PQ-O, TRIG, OVWR | Present; clock/output/GPIO routes partial |
| MODE | FLOW, PMOD, LOOP, VMOD, CHLD, IMG, PONG, SONG, TCHY, AUTO, AGEN | Present; all transition/persistence/generation paths need differential coverage |
| ETC | INFO, SD, BATT, ADV, RSET | Present; device telemetry and native card/transport semantics partial |
| ADV | CRSR, LEDS, RAM, LGHT, COLR, EYES, FIRE, 2-CH, USBP, HFC | Present; DSP routing/metrics/peripheral effects differ or are simulated |
| PATT | Slot/occupied/loaded identity; sounds ON/OFF; load/save/delete; confirmations | Partial native storage and full sound state |
| KIT | Slot/load/save/delete; background I/O; source metadata; custom KIT 0 | Partial, different storage backend |
| SMP | Folder/file browsing, loaded source identity, preview modes, seek/end, reverse, load/delete | Present UI; exact playback/card identity and failure behavior need port |
| PSET | Per-voice slots 1–99, load/save/delete, return to DRAW/SINGLE | Present UI/local storage; native `.pset` persistence missing |
| BPM | Fractional and whole tempo, source and brightness | Present; timers, source arbitration and persisted behavior need oracle |
| Held editors | Velocity, probability, condition, channel volume; SHIFT; copy/paste | Present subset; exercise scope/page/channel rules and boundaries |
| SONG | 64 positions, empty entries, pattern/page/bank resolution, transport | Present model; compare semantics and full saved arrangement |

### Filter and sound inventory

| Voices | Controls to certify |
| --- | --- |
| Samples 1–8 | HCUT, LCUT, RVRB, BITC; RES, DTNE, OCTV 0…48, TIME 0…22; ATTC, DCAY, SUST including zero, RLSE; DLAY, bipolar VOLUME, TRIG MONO/MULT |
| CH11 | HCUT, LCUT, RVRB, BITC; CUT, RES, FLT, DLAY; WAVE 0…16, INST 0…12, CENT, SEMI; ADSR; LFO R/D, SPAN, ARP |
| CH13/14 | HCUT, LCUT, CENT, BITC; CUT, RES, FLT, DLAY; DTNE, OCTV, WAVE; ADSR; LFO R/D, SPAN, ARP |
| All relevant paths | Per-control defaults/reset/min/max/step, focus readout, live application to all poly slots, fast-filter assignment, loaded preset behavior |
| Mix/output | Voice volume, NeoSlider velocity scaling, mute INST/NEXT, full mute, solo, group/ALL gains, preview, MAIN taper, DRV, limiter, reverb sends, line/headphone/speaker/USB routing |

### Sequencing, lifecycle and integration inventory

- DRAW/SINGLE painting, replacement of shadowed notes, erasure, quantization, cursor and page navigation, grid/MIDI pitch identity and channel restrictions.
- All velocity/probability/condition values, condition counters, same-step collisions/chords, manual auditions, fills and final drops.
- Global versus page mutes, PMOD behavior, LOOP, per-voice VMOD length/offset/loop/mask/edit state and SONG arrangement.
- Copy/paste, cross-channel paste, channel/octave SWAP, SHIFT scope and pitch limits, confirmation/cancel and loaded identity.
- FN short/long/release namespace, direction, subpattern selector, bank preview/page navigation and release commit; no input fallthrough.
- TOUCHY five-voice play, velocity, octave/effects, recording, entering/exiting and disabled gestures.
- AUTO and all AGEN music/assignment/source/edit/view/stop states, seeded repeatability and preparation timing.
- External buttons/pads, encoders, NeoSliders, Launchpad, MIDI input/output and remote inputs with explicit precedence.
- Recording, preview/monitor modes, sample replacement, KIT/PSET/pattern saves and cancellation during playback.
- EEPROM invalid-byte handling, defaults, migrations, autosave, power-cycle recovery, reset options, card errors and missing media.
- Every logical display/ring/strip/pulse output, overlay priority, boot/screensavers/DEMO and inactivity behavior.
- All native file/protocol formats and failure paths, not only successful transfer of notes and BPM.

## 7. Recommended port architecture

### Decision: share firmware behavior instead of extending two independent engines

A complete 1:1 target is poorly served by indefinitely copying C++ changes into a separate JavaScript device model. Preferred direction: extract a portable firmware core and compile it for a native reference runner and browser WebAssembly. Retain JavaScript for DOM, accessibility, file dialogs, MIDI/serial permissions and the optional import/transfer shell.

This is a recommendation with a feasibility gate, not a claim that the full Teensy sketch already compiles for the web. Arduino globals, register/ISR code, DMA/PSRAM assumptions, dependency patches, oscillator tables and AudioStream scheduling must be isolated deliberately. Preserve firmware behavior during that extraction with the native runner and existing hardware tests.

| Option | Benefit | Cost/risk | Decision |
| --- | --- | --- | --- |
| Continue manual JS translation | Lowest immediate disruption | Persistent drift; separate arithmetic, RNG and DSP implementations; expensive proof forever | Keep only as a temporary compatibility path |
| Shared portable C++ core + native/WASM targets | Same control/music/storage algorithms, potential DSP reuse | Significant boundary extraction and dependency portability work | Preferred, subject to phase 1 spike |
| Whole MCU/board emulation | Potential binary-level execution | Large peripheral/audio/USB model; performance and toolchain work not established here | Fallback research only if source portability proves unsuitable |

If portable DSP is infeasible for a dependency, either port that dependency with a reference harness or record the unresolved blocker. Do not silently relax the requirement to “sounds close.”

### Proposed boundaries

1. **Device core:** state, control FSMs, menu/parameter schemas, sequencing, RNG, generation, bank/record/storage jobs and logical render output.
2. **Hardware abstraction:** deterministic time/timers, encoder/touch/button/ADC input, EEPROM, SD filesystem, MIDI/serial endpoints, logical GPIO, sensor/health/resource inputs.
3. **Audio core:** firmware sample/synth/effect graph at firmware sample rate/block size; explicit event queue and logical buses. Native runner renders offline; browser consumes the same block engine.
4. **Browser host:** WebAssembly lifecycle, persistent virtual card, permission-backed capture/MIDI/serial adapters and frontend rendering. DOM events become the same core input events as physical hardware.
5. **Differential runner:** identical initial images and traces into native reference and browser core; compare state, pixels, events, file effects and PCM.

Browser audio should use an AudioWorklet host for deterministic block processing, with core ownership and transport threading settled in the spike. Avoid maintaining independent device state in the worklet and UI. Timestamp and queue events; UI can read snapshots. Browser resampling belongs at the output boundary, outside the digital parity reference.

Do not put DOM, async browser filesystem calls or modal dialogs in the firmware core. Preserve cooperative I/O transitions with explicit completion events. Do not let promise completion order decide which bank or sample wins.

### Canonical state and serialization

Publish a state manifest mapping every firmware field to its owner, persistence scope, default, validation and snapshot representation. Include transient selectors/jobs/held notes as well as serialized `Device`/`GlobalVars`. Use explicit fixed-width external formats rather than assuming a WASM compiler has the Teensy ABI. Legacy raw files still require an adapter matching the firmware ABI exactly.

Generated menu/filter/icon/default data should come from firmware sources or shared definitions with a deterministic export step. Schema generation must not replace behavioral handler parity.

## 8. Implementation phases and reviewable deliverables

The sequence below is proposed future work. Nothing in this document authorizes implementation or deployment.

| Phase | Deliverable | Dependencies | Exit gate |
| --- | --- | --- | --- |
| 0 — Baseline and contract | Version/profile/card/EEPROM/RNG manifest; feature ledger; current native/hardware fixtures; historical failure triage | None | Known test failures classified; every gap has an owner/test target; reproducible baseline |
| 1 — Portability spike | Minimal native and WASM harness proving input→state→frame, sample block processing, virtual clock and one filesystem job | Phase 0 | Demonstrated toolchain/dependency strategy, measured browser CPU/latency/memory, no assumed MCU emulation |
| 2 — Shared state and controls | Core state/input/menus/defaults/render path; current DRV, SUST and volume overlay rules; profile adapters | Phase 1 | Full menu/control/schema parity and deterministic UI traces across layouts; existing user workflows preserved |
| 3 — Musical engine | Shared sequencer, clocks, conditions, RNG, mutes, fills, loops, SONG, AUTO/AGEN and resident banks | Phases 1–2 | Exact long-running event/state traces; complete FN/subpattern lifecycle; no animation-frame timing dependence |
| 4 — Virtual card and persistence | Native patterns/settings/presets/kits, writable SD, transactional jobs, autosave/recovery and source metadata | Shared state; can overlap phase 3 | Bidirectional file compatibility and fault-injection corpus; save/load during playback stays responsive |
| 5 — Audio port | Native sample player, WSOLA, synths, filters, effects, gains, limiter and buses in browser audio host | Phase 1 spike; state/events from phase 3 | Exact event allocation plus offline PCM gates; measured realtime operation under maximum supported load |
| 6 — Inputs, recording and I/O | Browser capture adapter, record/monitor state machines, virtual/real MIDI, GPIO, NeoSlider/external panel, Launchpad, serial/settings/remote APIs | Phases 2–5 | Complete input/output/protocol traces, recording PCM/file tests and profile/hotplug/denial coverage |
| 7 — Full UI and integration | Dynamic animations, overlays, storage progress, browsers, orientations, mobile/accessibility and optional import tools through shared core | Phases 2–6 | Current firmware frame suite and full workflow suite pass; no alternate browser-only instrument rules |
| 8 — Cutover and release | Remove superseded duplicate device/DSP paths, migrate browser data, package fixtures/docs and release checklist | All prior phases | Final definition of done; separately authorized deployment |

The phases deliberately allow early UI parity without pretending the project is complete before sound and files match. The DSP spike is early because it can change the entire architecture. No day/week estimate is credible until that spike establishes dependency portability and realtime cost.

### Suggested work packages

- **WP01:** Current firmware baseline, dirty-source hashes and dependency lock/patch inventory.
- **WP02:** Scenario runner and state/event/LED snapshot format; Node-compatible test launcher.
- **WP03:** HAL extraction, deterministic timer and seeded RNG.
- **WP04:** Menu/filter/default data and current confirmed UI/parameter gaps.
- **WP05:** Sequencer/clock/condition/mute/fill/loop/SONG port.
- **WP06:** A–H resident subpattern families, FN selector and cooperative bank operations.
- **WP07:** Virtual SD, full pattern ABI/extensions, transactional recovery and settings backup.
- **WP08:** KIT/PSET/native PCM persistence and source metadata.
- **WP09:** Sample engine/WSOLA/envelopes/voice allocation.
- **WP10:** CH11/13/14 synthesis and all modulation/waveform/instrument behavior.
- **WP11:** Effects/mix/limiter/output buses and native parameter scales.
- **WP12:** Recording/input monitoring and sample lifecycle.
- **WP13:** MIDI, Launchpad, external panel/NeoSlider/GPIO and serial/settings/remote adapters.
- **WP14:** Dynamic visuals, overlays, orientation and browser shell migration.
- **WP15:** Full differential qualification, migration checks, docs and cutover.

Every package must include the firmware symbols/paths it covers, previously divergent paths it removes, and an independent acceptance trace. Work may be split after implementation is authorized; this audit did not delegate or start those packages.

## 9. Verification design

### Deterministic reference runner

For each case provide firmware identity/profile, complete initial EEPROM/card bytes, sample/patch state, RNG seed/algorithm and timestamped inputs. Advance time explicitly. Export:

- Canonical state after each input and meaningful timer/job transition.
- Note-on/off/voice-claim events with exact pitch/velocity/condition metadata.
- MIDI/serial/GPIO/peripheral messages with logical timestamps.
- Matrix pixels and all ring/strip outputs before host display transforms.
- Created/changed/deleted file bytes and completed storage job identities.
- Per-bus PCM blocks before codec/host resampling.

Compare intermediate states, not only final screenshots, so a wrong transient cannot cancel itself before the assertion. Track real firmware errors separately from undefined behavior; a port must not invent a policy for uninitialized or target-specific behavior without documenting the decision.

### Test matrix

| Axis | Required cases |
| --- | --- |
| Profiles | Canonical Launchpad build, MCP build, external-panel build; each applicable reverb quality |
| Layouts | 16×16 / 32×16 and firmware orientation modes, coordinate/ring transforms |
| Voices | Samples 1–8 and synths 11/13/14; preview/voice 0 and reserved/control rows as applicable |
| Inputs | Every encoder turn/click/hold/release, FN modifier, all pads/chords, external buttons, ADC/faders, MIDI and remote |
| Timing | Just before/at/after hold/overlay/debounce/storage/transport deadlines; simultaneous events; timer wrap where relevant |
| Transport | Stopped, playing, internal, MIDI clock, analog EXT, SYNC signs, start/continue/stop, clock lost/resumed |
| Data | Empty/full/sparse grids, same-step polyphony, extreme pitches/metadata, all banks, all song positions, legacy/current/corrupt files |
| Sound | Every instrument/waveform and parameter endpoints; mono/poly steal, release, mute NEXT/INST, clipping, reverb/delay tails |
| Persistence | Fresh/legacy/invalid EEPROM, card absent/full, interrupted save at each stage, missing sample, reload/migration |
| Host | Supported desktop/mobile input mapping, audio suspend/resume, denied permissions, unplug/replug and background throttling |

### Numeric and audio gates

Integer state, pixels, protocol bytes, file bytes and deterministic event order must match exactly where the contract defines exactness. Musical deadlines should match the reference clock tick/sample resolution, not an arbitrary loose millisecond threshold.

For shared deterministic DSP, require exact digital blocks where compiler/platform arithmetic permits. If floating-point implementations differ, quantify maximum absolute/relative error, timing, spectrum and long-tail divergence; set thresholds from measured native-versus-Teensy references before accepting a port. Record any unmet bit-exact target explicitly. Do not substitute “frequency within tolerance” for waveform equality.

Use impulses, sweeps, DC/silence, extreme gain combinations, canned recordings and known musical patterns. Match sample bytes, parameter defaults, sample rate, block size, startup phases and RNG. Audio node mocks remain fast structural tests, but are not the audio fidelity gate.

### Hardware confirmation

After native/WASM traces agree, replay a representative current-firmware scenario corpus on a device with matched card/EEPROM/profile. Capture logical LED/event state and digital USB audio where available; account explicitly for routing and capture delay. Do not run destructive file/reset scenarios on a user's real card without a dedicated test image and authorization.

## 10. Risks and controls

| Risk | Control |
| --- | --- |
| Firmware keeps changing during port | Pinned baseline; every subsequent firmware change runs parity tests and updates the ledger |
| Tests encode old SIM behavior | Source-backed expectations, independent oracle and explicit fixture review |
| C++ core still depends on MCU globals/ISR/DMA | Early portability spike; HAL boundary; preserve hardware builds throughout extraction |
| Raw `Device` file ABI differs across compilers | Explicit legacy codec with verified offsets/size; real firmware fixture round trips |
| Shared core extraction changes hardware behavior | Native/device differential tests and hardware build gates for each extraction |
| Browser audio deadline misses under maximum load | Profile CPU/allocations, avoid audio-thread blocking/allocation, match resource limits, stress full polyphony/effects |
| UI and audio core disagree about time/state | One canonical event/time model, ordered messages and snapshot versioning |
| RNG/float/integer conversion differences | Match firmware semantics and test overflow/truncation/rounding with compiled vectors |
| Storage promise races or wrong source identity | Cooperative jobs with ownership/cancel tokens and fault injection at each transition |
| Browser permissions mistaken for missing firmware features | Adapter-layer status; core I/O still testable through virtual endpoints |
| Browser preferences/card migration loses existing work | Versioned migration tests, export/backup path and explicit data ownership |
| Scope gets reduced to attractive screenshots | Mandatory event/file/PCM gates and unresolved-gap ledger at release |

## 11. Definition of done

The 1:1 port is complete only when:

- [ ] Every firmware input, menu/control, editor, mode, state transition and output has an entry in the coverage ledger.
- [ ] Every confirmed gap G01–G19 is closed or has a user-accepted, explicit physical-host limitation; no functional approximation is hidden by a label.
- [ ] The chosen firmware source/profile/card/EEPROM identity is visible in generated test reports.
- [ ] The current-firmware differential suite passes state, event, framebuffer/rings, storage and protocol comparisons across profiles/layouts.
- [ ] Resident bank selection/save/reload works through firmware gestures in SIM, independent of MIDI importer preview.
- [ ] Full native pattern/settings/kit/preset round trips and transactional recovery pass.
- [ ] Sample and synth DSP, effects, routing and recording meet the agreed digital audio gates.
- [ ] MIDI/clock/GPIO/peripheral semantics pass through virtual interfaces and supported physical browser adapters.
- [ ] Browser real-time, hotplug, permission, suspension and mobile input tests pass without redefining instrument rules.
- [ ] Existing browser user data migrates safely, and optional import/transfer/accessibility features operate through the same core.
- [ ] Historical fixture changes and currently failing tests are explained; none are simply deleted or loosened to obtain green output.
- [ ] A matched current physical-device validation corpus confirms the port's observable behavior.
- [ ] Obsolete duplicate device/DSP implementations and contradictory documentation are retired after successful cutover.
- [ ] Deployment is a separate, explicitly authorized action.

## 12. Recommended first implementation step, when authorized

Start with phase 0 and the native/WASM feasibility spike. Carry G02–G05 as a small, concrete first parity milestone, but implement them through the chosen shared architecture rather than adding another lasting translation layer. Prove one complete path—physical-style input → firmware state → exact logical pixels → one audio block → persisted/reloaded state—before scaling to the whole instrument.

This file is the only intended repository change from the audit. Firmware, SIM implementation, test sources and deployment were left unchanged by this planning task; earlier work in this chat remains separate.

## Appendix: audit source fingerprint

Firmware aggregate SHA-256: `b0f5565c804608fffb9cc0cfb9a0a8762c91e60175ec5494c51aaf8eb8341431` over 80 source/config/script files. Scope: top-level `platformio/` files with suffix `.ino`, `.cpp`, `.h` or `.ini`, plus `.cpp`, `.h` and `.py` files recursively in its `src/` and `scripts/` directories. Dependencies under `.pio/` are excluded; their lock/patch manifest remains a phase-0 deliverable.

Aggregate procedure: sort repository-relative POSIX paths; for each file hash its raw bytes with SHA-256, then feed UTF-8 `relative_path + NUL + lowercase_file_hash + newline` into an aggregate SHA-256. This records the dirty firmware tree inspected here, not just HEAD.

Key SIM files inspected (SHA-256):

| File | SHA-256 |
| --- | --- |
| `tools/sim/src/firmware/device.js` | `0aca1b943e66fa093c63006d7aeb913f02155b8bde92675a5a08a5d9fa5047cb` |
| `tools/sim/src/firmware/screens.js` | `15111837d2d99afd488979d58ea24f9b77fc9c3ea8bce348c6f3a6009c49230a` |
| `tools/sim/src/firmware/const.js` | `0c51026368aef9fbee1b10e7920beb082b72049e24a10aa917e2ed2a45a2681b` |
| `tools/sim/src/audio/engine.js` | `e5ce4dbb5540af1e31a607dba46c916f0024dc5a1da54525f543d7b069bb0da7` |
