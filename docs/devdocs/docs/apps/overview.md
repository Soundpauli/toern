---
title: What apps can do
description: Available app capabilities, public headers, limitations, and examples.
---

# Build your own TŒRN app

An app can own its complete screen, graphics, controls, musical behavior, and audio engine while using the framework for hardware input, matrix drawing, voices, transport, and shared sequencer operations. This section documents the public app interfaces in this checkout, including all functions declared in the four service headers below.

Apps are C++ modules compiled into the Teensy firmware. Adding an app requires rebuilding and flashing firmware; there is no runtime app installer, scripting VM, process isolation, or desktop-style window system. App UI belongs in its app folder. Reusable sample/filter screens remain framework services.

## Available capabilities

| Build this | What is available | Boundary / app responsibility |
| --- | --- | --- |
| An instrument, drum pad, or custom control screen | Four encoders with RGB indicators and buttons; five debounced touch inputs; lifecycle callbacks | Define the screen, gestures, touch edge detection, state, and exit action yourself |
| Graphics, animations, meters, icons, and scrolling labels | Matrix pixels, text, font columns, standard colors, voice colors, indicator drawing | Logical coordinates start at 1; query dimensions for 32×16 and legacy 16×16 layouts. Animation and icon assets belong to the app |
| A sample/synth instrument | Trigger loaded sample voices 1–8, poly synth 11, mono synths 13–14; adjust volume and stored filter parameters | Voices and settings are shared with the sequencer. Audition pitch is a grid row, not a MIDI-note argument |
| Recording and sample selection | Open the sample browser or filter screen; arm/stop fast recording into sample voices 1–8 | Recording is asynchronous and uses the existing framework capture flow |
| A transport or song arranger | Start/pause, inspect BPM, read/write the 64 song slots, enable song mode | No public app BPM setter or generic project save/load function. Song slot writes update RAM; they do not themselves save a file |
| A pattern editor, generator, or continuation tool | Working note-grid access, editor synchronization, page mutes, harmony/groove analysis, generation and evolution primitives | Validate indices and coordinate with timer callbacks; own generation rules, settings, undo, and workspace |
| An editor extension such as PAINT or PONG | Image-editor policy, grid-note audition, app-owned editor loop/overlay callbacks | PAINT owns its settings UI; the shared editor supplies painting behavior. PONG owns its complete physics, collision and tail engine |
| A live generative performance | Optional separate editable/output grids, record-step mapping, per-voice volume/mute policy, step callbacks, overlays | One registered performance provider; AGENT uses it in the full build. Buffers and musical scheduling belong to the provider |
| A standalone audio player, looper, or DSP source | Connect one app-owned stereo `AudioStream` to headphone and USB output; prepare exclusive playback; mute the sequencer mix | Own the decoder, files, buffering, audio graph, transport, and all player UI. Only one app stereo output reservation at a time |
| A USB/external controller integration | Shared cursor/note/transport/mute/volume/subpattern operations and optional controller events/overlay | Own the hardware protocol and feedback. One controller provider; NOVATION uses it in the full build |
| A background service without a screen | `onBackgroundLoop` and `APP_FLAG_BACKGROUND_SERVICE` | Omit `APP_FLAG_SHOW_IN_APPS_MENU` for a headless service. Keep work short; background ticks depend on the host loop path |
| An optional background instrument over the stock UI | `onBackgroundLoop`, `onTouchMask`, and `appTriggerVoice` | Keep enable state in the app; reserve only the needed pads and yield to other foreground apps. Nonselecting audition preserves the stock voice/cursor |
| App-owned files, MIDI, hardware peripherals, or custom synthesis | Arduino/Teensy SDK and configured libraries, such as `SD`/`File`, Teensy Audio, and USB host support in suitable builds | These are lower-level SDKs, not additional app-service wrappers. Respect existing SD, MIDI, I²C, timer, pin, and audio ownership |

## Pick an interface

| Header in `platformio/` | Use it for | Reference |
| --- | --- | --- |
| `toern_app_api.h` | `Mode`, `ToernApp`, flags, registration, UI/input, voices, screens, transport, pattern access, custom stereo output | [Lifecycle and example](./build-an-app), [complete core API](./api-reference) |
| `toern_app_performance.h` | `ToernNoteGrid`, `ToernPerformance`, optional playback/edit layer and fill requests | [Performance API](./performance-and-generation#performance-provider) |
| `toern_app_generation.h` | Analysis, harmony, groove, placement, and page evolution | [Generation API](./performance-and-generation#generation-api) |
| `toern_app_controller.h` | External-controller operations, `ToernController` events, and overlays | [Controller API](./controller-api) |
| `toern_app_types.h` | Packed `Note`, condition constants, `FilterType`, grid dimensions | [Data and indexing](./api-reference#data-and-indexing) |
| `toern_app_palette.h` | `CRGB` UI color constants | [Palette](./api-reference#palette) |
| `toern_apps_config.h` | Built-in app enable flags | [Build profiles](./build-an-app#build-and-install) |

`toern_app_api.h` already includes the types, palette, config, and performance headers. Include generation/controller headers explicitly when needed. The callback and function references distinguish app operations from host dispatch helpers: a declaration being public does not mean an app should call the host's dispatcher every frame.

## Current limits

- The registry holds at most 16 apps. Use a unique short ID and stable, static objects. ID uniqueness is an author responsibility.
- There is no generic app callback for incoming MIDI notes, CC, clock, USB packets, or SD completion. A controller/backend may implement its own polling or driver, with shared-resource coordination. Do not independently drain the firmware's MIDI input stream.
- There are no public app wrappers for arbitrary project/sample loading by path, preset management, synth-envelope configuration, tempo changes, or network requests. A [namespaced app-preferences store](./api-reference#versioned-app-preferences) is available; existing assigned settings bytes also retain their [read/write API](./api-reference#app-preferences-in-existing-settings). Do not reuse another component’s offsets. Use the existing screen services where appropriate; a new reusable capability should get an explicit framework API.
- `appSetVoiceFilter` is a low-level stored-parameter operation, not a typed synth/effect API. Its index/value bounds are the caller's responsibility; see [filter constraints](./api-reference#voices-and-parameters).
- Framework calls use shared state and are not generally reentrant. Playback-timer callbacks must remain bounded. SD access, allocation, I²C, rendering, and LED flushing belong outside timer/audio callbacks.
- RAM, ITCM, audio blocks, SD bandwidth, and USB-host support depend on the build. Do not assume a provider slot or large workspace is free just because an app registers successfully.

## Complete app examples

Each app has its own README explaining behavior, APIs, functions, and graphics. The [source app index](https://github.com/Soundpauli/toern/tree/main/platformio/apps) lists their independent build profiles.

| Example | Useful when building | Compile flag |
| --- | --- | --- |
| [DEMO-BTN](https://github.com/Soundpauli/toern/blob/main/platformio/apps/4demo/README.md) | A minimal ON/OFF background instrument: touch 4 triggers channel 13 at C4 while stock UI and transport remain available | `TOERN_APP_4DEMO` |
| [Template](https://github.com/Soundpauli/toern/blob/main/platformio/apps/_template/README.md) | A new UI app with encoders, pads, voice playback, and child screens | Your own optional flag |
| [KITTY](https://github.com/Soundpauli/toern/blob/main/platformio/apps/touchy/README.md) | A touch instrument with voice settings and recording gestures | `TOERN_APP_TCHY` |
| [MP3-PLAY](https://github.com/Soundpauli/toern/blob/main/platformio/apps/backing/README.md) | An app-owned WAV player, browser, play/pause/previous/next graphics, and stereo output | `TOERN_APP_BACK` |
| [SONG](https://github.com/Soundpauli/toern/blob/main/platformio/apps/song/README.md) | A song-arrangement editor with its own UI and transport controls | `TOERN_APP_SONG` |
| [AUTOGEN](https://github.com/Soundpauli/toern/blob/main/platformio/apps/auto/README.md) | Offline page continuation using shared generation primitives | `TOERN_APP_AUTO` |
| [AGENT](https://github.com/Soundpauli/toern/blob/main/platformio/apps/agen/README.md) | A performance provider with RAM output, scheduling, and musical policy | `TOERN_APP_AGEN` |
| [NOVATION](https://github.com/Soundpauli/toern/blob/main/platformio/apps/launchpad/README.md) | USB controller protocol, feedback, shared sequencer controls, and overlay | `TOERN_APP_LAUNCHPAD` |
| [REMOTE](https://github.com/Soundpauli/toern/blob/main/platformio/apps/remote/README.md) | A second TŒRN as an encoder/touch controller; both units enable REMOTE with MAIN/CONTROLLER roles | `TOERN_APP_REMOTE` |
| [PAINT](https://github.com/Soundpauli/toern/blob/main/platformio/apps/img/README.md) | App-owned image-paint settings using the shared editor | `TOERN_APP_IMG` |
| [PONG](https://github.com/Soundpauli/toern/blob/main/platformio/apps/pong/README.md) | App-owned ball physics, muted-note retriggers and editor overlay | `TOERN_APP_PONG` |
| [FIREWORK](https://github.com/Soundpauli/toern/blob/main/platformio/apps/firework/README.md) | Black-matrix rockets, colourful bursts, a sample trigger on each explosion, and encoder-1 recording chopped onto voices 1–8 | `TOERN_APP_FIREWORK` |

The default `teensy41` build enables AGENT, KITTY, NOVATION, REMOTE and LOOPER.
AUTOGEN, MP3-PLAY, PAINT, PONG, FIREWORK, SONG and DEMO-BTN default to `0` but remain
available as opt-in apps. `teensy41-base` sets every optional app flag to `0`. Set app flags with `-D FLAG=1` or
`-D FLAG=0`. Compilation is separate from the runtime ON/OFF switch.
Single-app profiles and a combined-profile example are listed in the
[source app/flag catalogue](https://github.com/Soundpauli/toern/blob/main/platformio/apps/README.md#app-selection-and-other-build-options).

Other optional framework flags are `TOERN_REMOTE_CONTROL` (computer/MCP serial
remote), `TOERN_USB_HOST` (shared host hardware), `TOERN_LAUNCHPAD_HOST` (legacy
NOVATION backend), `TOERN_EXT_TOUCH` (MODULR hardware), `TOERN_TREEVERB_QUALITY`
(`0` light / `1` balanced / `2` full), `TOERN_AUDIO_MEMORY_BLOCKS` (default `96`)
and `USBHOST_PRINT_DEBUG` (host logging). These do not add APPS entries. Stock
sample/synth voices, sequencing, recording and storage remain part of the basic
framework. Instrument-definition plugins have not been implemented.

All compiled UI apps launch from **MENU → APPS**, using encoder 4 to browse and short-press to launch; hold it to return to the root menu. Exiting an app returns to the APPS list with that app selected. App entries show a name and a single navigation indicator. MODES contains only FLOW, P-MODE, LOOP, V-MODE, and CHILD.

Start with [Build an app](./build-an-app). For memory and hardware context, see [memory](../contributing/memory), [audio graph](../audio/graph), and [MIDI/clock](../subsystems/midi-clock).

FIRE has the reserved flag `TOERN_APP_FIRE=0` and is archived as inactive `.bak` source and has no APPS entry or active firmware profile. Its example callbacks and reserved preference bytes remain documented for compatibility. DEMO-BTN uses the final APPS position.
