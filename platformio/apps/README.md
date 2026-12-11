# Standalone firmware apps

Each active folder is a complete firmware app. FIRE is an inactive source archive. `app.cpp` compiles its `.ino` entry point
as a separate C++ translation unit. Apps register through `TOERN_REGISTER_APP`;
the framework does not include app sources and apps cannot see private sketch
globals. Optional companion files compile beside the entry point.

The app owns its state, mode, UI layout, icons, encoder/touch behavior and musical
or playback policy. The framework supplies hardware input, LED/font primitives,
voices, shared pattern operations, transport, storage and audio output.

| App | App-owned implementation | Standalone build |
| --- | --- | --- |
| [AGENT](agen/README.md) | `agen_engine.ino.h`, `agen_display.ino.h`, assignments and settings in `toern_app_agen.ino`; theory/scheduler headers | `teensy41-app-agen` |
| [MP3-PLAY](backing/README.md) | Folder browser, play/pause/previous/next icons, clock, scrolling and transport in `toern_app_backing.ino`; `play_backing_track.*` owns the WAV player | `teensy41-app-backing` |
| [AUTOGEN](auto/README.md) | Base-range/page-count screen in `toern_app_auto.ino`; continuation policy in `auto_engine.ino.h` | `teensy41-app-auto` |
| [SONG](song/README.md) | Arrangement editing, playback controls and the complete matrix display in `toern_app_song.ino` | `teensy41-app-song` |
| [KITTY](touchy/README.md) | Five-pad mappings, voice settings, recording gestures and instrument screen in `toern_app_touchy.ino` / `touchy_display.ino.h` | `teensy41-app-touchy` |
| [NOVATION](launchpad/README.md) | Enable screen and overlay in `toern_app_launchpad.ino` / `launchpad_display.ino.h`; USB protocol, grid mappings and feedback in `toern_launchpad.cpp` | `teensy41-app-launchpad` |
| [REMOTE](remote/README.md) | MAIN/CONTROLLER setup and input-only USB control in `toern_app_remote.ino`; versioned protocol in `remote_protocol.h` | `teensy41-app-remote` |
| [PAINT](img/README.md) | Image-paint settings and controls in `toern_app_img.ino`; uses shared editor policy | `teensy41-app-img` |
| [PONG](pong/README.md) | Enable/speed screen in `toern_app_pong.ino`; complete ball/collision/tail engine in `pong_engine.ino.h` | `teensy41-app-pong` |
| [DEMO-BTN](4demo/README.md) | ON/OFF background touch-4 → channel-13 C4 instrument and screen in `toern_app_4demo.ino`; preserves stock UI and transport | `teensy41-app-4demo` |

For example, build the framework plus AGENT only:

```sh
pio run -d platformio -e teensy41-app-agen
```

`teensy41-base` contains no optional apps. `teensy41` includes all apps. These
profiles produce firmware for the same instrument; “standalone” means independent
app modules using the framework, not firmware for different hardware.

## Framework interfaces

- `toern_app_api.h`: registry, lifecycle, mode/encoder limits, touch/button events,
  LED/font/indicator drawing, voice parameters, sample/filter screens and transport.
- `toern_app_generation.h`: shared note placement, harmony/groove analysis and page
  evolution used by DRAW/NEW and the generator apps.
- `toern_app_performance.h`: optional output/edit grids, timer callbacks, voice
  state and drawing callbacks. AGENT supplies the provider; the base behaves like
  the ordinary sequencer when no provider is registered. Runtime buffers and
  musical rules belong to AGENT.
- `toern_app_controller.h`: sequencer/voice/subpattern operations and optional
  controller notifications/overlays. The Launchpad app supplies the USB mapping
  and visual feedback.
- `appConnectStereoOutput` / `appDisconnectStereoOutput`: reserve/release a stereo
  source on the headphone and USB output buses. MP3-PLAY owns the source and decoder;
  the framework owns only the output connections and mixer lanes.

All UI apps appear only under **MENU → APPS**. Turn encoder 4 to select an app,
short-press to launch, or hold to return. Launcher entries show the app name and
one navigation indicator; no extra launch prompt. Touch 1 exits foreground apps by default, including apps without a touch callback. Apps that use that pad themselves set `APP_FLAG_CUSTOM_TOUCH1` (TOUCHY does this). A held entry touch is ignored until release. App exits return to this list
with the app just left selected. The APPS root uses its own smiling user icon. MODES contains only sequencing
settings. App controls and rendering do not live in `toern_menu.ino`,
`toern_ui.ino` or `audioinit.h`.
Sample browsing and filter editing remain framework services.

## Adding an app

See the [template README](_template/README.md) for its APIs, graphics, callbacks and setup steps.

Copy `_template/toern_app_template.ino.example` to a new folder, include
`toern_app_api.h`, and add an `app.cpp` containing an include of that entry point.
Keep all UI and policy in the folder. Use a compile flag around the complete app
implementation to make disabling it remove its state, registration and engine.
Do not add private `extern` declarations or app-specific branches to core files.

## Validation

Build the full firmware, base and all ten app profiles, then run:

```sh
python3 _debug/tests/test_app_builds.py
python3 _debug/tests/test_4demo_app.py
python3 _debug/tests/test_app_performance.py
python3 _debug/tests/test_apps_navigation.py
python3 _debug/tests/test_fire_app.py
python3 _debug/tests/test_autogen.py
python3 _debug/tests/test_autogen_menu.py
python3 _debug/tests/test_backing_track.py
```

The build check inspects linked ELF symbols, including absence of AGENT's workspace
and MP3-PLAY's audio source from other apps. Host tests exercise the actual engines,
UI/input callbacks and framework dispatch with mocked hardware. Physical encoder,
LED, SD and audio behavior still needs verification on an instrument after flash.

## App preferences

Apps register `TOERN_APP_PREFERENCES(app, version, byteCount, save, load, ready, busy)`
with fixed-size, app-owned callbacks. The framework polls changed preferences,
defers writes during audio/recording/SD activity, and saves them in the shared
ETC → SETS snapshots and automatic backup. Records use stable app IDs; builds
that omit an app preserve its saved record. Missing or incompatible records
load defaults. Reboot restores enable switches; transport playback remains stopped.
PAINT and FIRE keep their existing allocated global-settings bytes.

Run `python3 _debug/tests/test_app_preferences.py` for record/EEPROM fault checks;
`test_settings_snapshots.py` and `test_settings_presets.py` cover snapshot and SETS integration.

FIRE is archived: all four source files in `fire/` have `.bak` suffixes and are excluded from firmware. Its legacy preferences remain reserved for preset compatibility.
