---
title: Core API reference
description: Complete public app registry, graphics, input, voice, transport, pattern, and audio-output functions.
---

# Core API reference

Include `toern_app_api.h`. This page lists every function declared there. [Performance/generation](./performance-and-generation) and [controller](./controller-api) services have separate references. Signatures show defaults; references and pointers use normal C++ lifetime rules. This is a source API, not a versioned binary plugin ABI.

## Data and indexing

| Value | Convention |
| --- | --- |
| Matrix | `x = 1..appMatrixWidth()`, `y = 1..appMatrixHeight()`; current main panel 32×16, legacy 16×16 |
| Touch pads | `0..4`; shared touch-state synchronization supports only `0..3` |
| Encoder APIs / button arrays | `0..3`; indicator drawing uniquely uses encoder numbers `1..4` |
| Voices | Sample `1..8`, poly synth `11`, mono synths `13..14`; `9`, `10`, `12` are not auditionable voices |
| Note grid | `grid[step][row]`; musical steps `1..256`, rows `1..16`. Allocation includes reserved indices: `[258][17]` |
| Pages | One-based; page start is `(page - 1) * appPatternWidth() + 1`; capacity is 8 pages at width 32 or 16 at width 16 |
| Song arrangement | Slot `0..63`; value `0` empty or pattern `1..16` |
| Volume / velocity | Volume `0..16`; note velocity `0..127`; audition clamps velocity to `1..127` |

`Note` is a packed five-byte record: `uint8_t channel, velocity, probability, condition, midiPitch`. Channel zero means empty; probability is `0..100`. `midiPitch` is `0..127` or `NOTE_MIDI_PITCH_NONE` (`255`) to derive pitch from the grid row. Preserve this layout when working with stored patterns. Condition `1` is used for ordinary notes; other condition encodings follow the shared sequencer, including `NOTE_CONDITION_FILL = 21`, `NOTE_CONDITION_GLIDE = 22`, and `NOTE_CONDITION_STEP_COUNT = 11`.

Other exported constants are `APP_PATTERN_ROWS = 16`, `APP_PATTERN_STEPS = 256`, `APP_PATTERN_COLUMNS = 258`, and `APP_DEFAULT_VELOCITY = 127`. `ToernNoteGrid` is `Note (*)[17]`, a pointer to step columns, not an owning container. Helpers do not universally validate arguments: validate indices before accessing a grid or a low-level parameter function.

## Registry and launch

Define a static `Mode` and `ToernApp`, then use `TOERN_REGISTER_APP(appVariable)` at file scope. [The app guide](./build-an-app) documents every descriptor field, callback, and flag.

| Signature | Behavior |
| --- | --- |
| `bool toernRegisterApp(ToernApp *app)` | Register a stable descriptor; false for invalid descriptors or a full 16-app registry |
| `int toernAppCount()` | All registered apps, including hidden/headless apps |
| `ToernApp *toernAppAt(int index)` | Zero-based registry index; null if out of range |
| `ToernApp *toernFindAppById(const char *id)` | First matching ID or null |
| `ToernApp *toernFindAppByMode(const Mode *mode)` | Match by mode pointer or return null |
| `ToernApp *toernActiveApp()` | App owning the current mode, or null on framework screens |
| `ToernApp *toernHomeApp()` | Enabled home app, which may be behind a framework child screen |
| `void toernLaunchApp(ToernApp *app)` | Invoke custom launch or default home/mode transition |
| `void toernLaunchAppById(const char *id)` | Find and launch; unknown IDs do nothing |
| `void toernSetHomeApp(ToernApp *app, bool enabled)` | Change home ownership and send `onEnable` notifications |
| `void toernExitCurrentAppToMenu()` | Disable home ownership, clear submenus, and return to the APPS list with the exiting app selected |
| `bool toernAppHasFlag(uint16_t flag)` | Check flags on the active app or enabled home app; a multi-bit mask tests whether any bit matches |
| `bool toernAppIsExclusive()` | Foreground app has `EXCLUSIVE_LOOP` |
| `bool toernAppPausesSequencer()` | Active/home app has `PAUSE_SEQUENCER` |
| `bool toernAppOwnsTouchPads()` | Foreground app has `OWN_TOUCH_PADS` |
| `bool toernAppClaimsTouch(int pad)` | Any registered `BACKGROUND_SERVICE` app reserves this pad via `onTouchMask`; invalid pads return false. Host input routing uses this; app callbacks decide their own enable/context policy |
| `bool toernAppAllowsChildScreens()` | Active/home app has `ALLOW_CHILD_SCREENS` |
| `bool toernAppMutesMainBus()` | Foreground app has `MUTE_MAIN_BUS` |
| `void toernAppServiceBackground()` | **Host dispatcher:** invoke eligible apps' background callbacks. The framework calls this; apps should not duplicate dispatch |

`ToernAppRegistrar(ToernApp *app)` backs the registration macro. `TOERN_APP_CONCAT` and `TOERN_APP_CONCAT_INNER` are token-concatenation implementation macros, not runtime services. `appsLauncherMode` is an exported host `Mode`; normally launch through the registry rather than modifying launcher state.

## USB controllers and synthetic panel input

These framework services are included by `toern_app_api.h`. REMOTE owns its
protocol and UI; NOVATION and REMOTE share the hardware host rather than creating
separate EHCI controllers. All calls belong in bounded loop callbacks.

| Signature | Behavior |
| --- | --- |
| `bool appUsbMidiHostAvailable()` | Whether this build includes host hardware support (`TOERN_USB_HOST`) |
| `bool appUsbMidiHostService()` | Lazily initialize one USBHost/USBHub/MIDI driver after the eight-second startup window, then poll Task at most every 1 ms; false when unavailable/not yet initialized |
| `MIDIDeviceBase *appUsbMidiHostPort()` | Current attached MIDI device or null. Include `USBHost_t36.h` before calling driver methods; check VID/PID and cable, and only drain recognized devices. One MIDI device at a time |
| `void appInjectPanelButtons(uint8_t buttons)` | Replace this synthetic source's held-button mask (bits 0–3); merge with physical holds through the ordinary button/FN state machine |
| `void appInjectPanelTouches(uint8_t touches)` | Replace this source's held-pad mask (bits 0–4); merge already-debounced external states with locally debounced physical pads through normal routing; no additional debounce delay |
| `void appInjectPanelTurn(int encoder, int delta)` | Queue relative steps for encoder 0–3; accept −512…512 per call, cap backlog at ±4096 and apply up to 64 per input poll using the current limits/step/FN policy |
| `void appReleasePanelInput()` | Release this synthetic source's holds and queued turns while preserving physical holds. One shared synthetic panel source; coordinate ownership between apps |
| `uint8_t appPhysicalPanelButtons()` | Physical encoder-button held mask, without synthetic/MCP holds; useful for a controller's local panel |
| `void appRefreshAudioRouting()` | Reapply main-bus routing after changing an active app's audio-mute capability |
| `void toernAppServiceInput()` | Framework dispatcher for `onInputLoop`; apps must not duplicate it |

`appPanelPhysicalButton`, `appPanelTouchHeld`, `appPanelButtonHeld`, and
`appApplyPanelTurn` are framework polling hooks, not app protocol callbacks.
Input injection is independent of whether the optional REMOTE app is compiled.

## Matrix, text, and indicators

Draw a complete frame in `onDraw`, then flush once. There is no app canvas, widget tree, automatic animation, or automatic play/pause icon: implement these graphics in your app.

| Signature | Behavior |
| --- | --- |
| `void appClearLeds()` | Clear the shared LED buffer |
| `void appSetPixel(int x, int y, CRGB color)` | Set a logical matrix pixel; outside coordinates are ignored |
| `void appDrawText(const char *text, int x, int y, CRGB color)` | Draw printable ASCII (`32..126`) using the shared five-pixel-high font, starting at `(x,y)` and extending through `y+4`; one column separates glyphs. Do not pass UTF-8/control characters |
| `void appDrawIntroWaves(uint32_t elapsedMs)` | Draw the boot intro’s two dim waves into the current frame, without logo or LED flush; app owns clearing, elapsed time and presentation |
| `void appShowLeds()` | Flush the LED buffer to hardware |
| `int appMatrixWidth()` | Current logical matrix width |
| `int appMatrixHeight()` | Current logical matrix height |
| `void appDrawIndicator(char size, char color, int encoderNumber)` | Draw a bottom-row indicator and update the encoder RGB LED; numbers `1..4` |
| `void appIndicatorPositions(int encoderNumber, int &x1, int &x2, int &x3)` | Get layout-aware indicator columns for encoder `1..4` |
| `int appGlyphWidth(unsigned char character)` | Font width for printable ASCII `32..126`; unsupported glyphs return width 3 |
| `uint8_t appGlyphColumn(unsigned char character, int column)` | Font bitmap column, indexed from zero; invalid glyph/column returns zero |
| `CRGB appVoiceColor(int voice)` | Current voice color; invalid indices return black |

Indicator sizes: `'S'` small, `'M'` medium, `'L'` large, `'C'` cross; widths adapt to the panel. Color codes: `G` green, `R` red, `X` blue, `W` white, `O` orange, `H` bright blue, `B` teal, `V` violet, `P` pink, `Y` yellow, `M` magenta, `C` current-channel color, `U` current-volume color, `D` dark red, `E` dark green, `N` cyan. Unknown colors draw black.

### Palette

`toern_app_palette.h` exports `CRGB` constants: `UI_WHITE`, `UI_RED`, `UI_GREEN`, `UI_BLUE`, `UI_YELLOW`, `UI_CYAN`, `UI_MAGENTA`, `UI_ORANGE`, `UI_BLACK`; `UI_DIM_WHITE`, `UI_DIM_RED`, `UI_DIM_GREEN`, `UI_DIM_BLUE`, `UI_DIM_YELLOW`, `UI_DIM_ORANGE`, `UI_DIM_MAGENTA`; `UI_BRIGHT_WHITE`, `UI_BRIGHT_RED`, `UI_BRIGHT_GREEN`, `UI_BRIGHT_BLUE`; `UI_BG_DARK`, `UI_BG_DIM`. You can also construct `CRGB(r, g, b)` for your app's own colors.

## Touch, encoders, and buttons

| Signature | Behavior |
| --- | --- |
| `bool appReadTouch(int pad)` | Physical debounced held state for pad `0..4`, including pads reserved by a background app; invalid pad returns false. Stock input readers hide reserved presses until release |
| `int appGetEncoder(int enc)` | Position in the current mode for encoder `0..3` |
| `void appSetEncoder(int enc, int value)` | Clamp to current mode limits, update its position and hardware counter |
| `void appSetEncoderRange(int enc, int minimum, int maximum, int value)` | Update current mode and hardware limits/position; minimum must be nonnegative and maximum at least minimum |
| `void appSetEncoderColor(int enc, uint32_t rgb)` | Set hardware encoder RGB in `0xRRGGBB`; does not rewrite `Mode::knobcolor` |
| `bool appButtonHeld(int enc)` | Whether encoder button `0..3` is currently held |
| `bool appButtonWas(int enc, uint8_t state)` | Compare the stored prior button event with a state code |
| `bool appButtonsMatch(const uint8_t states[4], uint8_t a, uint8_t b, uint8_t c, uint8_t d)` | True only when all four event values exactly match `a,b,c,d`; zero matches an idle event, not a wildcard |
| `void appSyncTouch(int pad, bool held)` | Synchronize shared touch/latch state for pads `0..3`; pad 4 is ignored |
| `void appNoteActivity()` | Notify idle/activity tracking about app interaction |

Use the callback's event array for actions and your own prior held state for touch edges. An app with `onButtons` owns its foreground button behavior, including encoder exits. Touch 1 exits foreground apps to APPS by default, even with no touch callback. Set `APP_FLAG_CUSTOM_TOUCH1` when the app supplies its own pad-0 action (as TOUCHY does).

## Voices and parameters

These operations act on shared instrument voices. App ownership does not allocate an independent synth or copy the sequencer's settings.

| Signature | Behavior |
| --- | --- |
| `void appPlayVoice(int voice, int pitch, int velocity = 100)` | Select the voice and audition it. **Pitch is the internal grid row**, not a MIDI-note number; use `appVoicePitchRow(voice)` for natural pitch |
| `void appTriggerVoice(int voice, int pitch, int velocity = 100)` | Audition through the same voice/FX path without changing the selected voice or cursor. Suitable for background instruments. Uses the same grid-row pitch and shared voice settings as `appPlayVoice` |
| `void appStopVoice(int voice)` | Send the existing base-pitch stop operation; not an all-notes-off/panic for a polyphonic voice |
| `int appVoicePitchRow(int voice)` | Natural grid row (`voice + 1` for supported voices), or `-1` for unsupported voices |
| `void appTriggerGridNote(unsigned step, unsigned row, bool allowMuted = false)` | Audition a stored grid cell, preserving its note properties. Validates steps `1..256` and rows `1..16`; `allowMuted` permits explicit retriggering of muted cells, as PONG does |
| `void appSelectVoice(int voice)` | Update current selected channel and its home cursor row |
| `void appSetVoiceVolume(int voice, int vol)` | Clamp stored volume to `0..16` and apply voice gain |
| `int appGetVoiceVolume(int voice)` | Stored channel volume; invalid voice returns zero |
| `int appGetEditVoiceVolume(int voice)` | Level the grid volume encoder shows, including P-MODE page volume and an active performance level |
| `void appSetEditVoiceVolume(int voice, int volume)` | Write that same grid volume path, including mute at zero and unmute when the level rises |
| `void appSetVoiceFilter(int voice, int filterType, int value)` | Write a stored parameter and apply the corresponding filter operation; caller must validate filter index/value |
| `int appGetVoiceFilter(int voice, int filterType)` | Read stored parameter, converted to int; invalid voice/index returns zero |
| `int appSynthTranspose(int voice)` | Channel 11 octave/transpose offset in semitones; zero for other voices |
| `bool appVoiceDisabled(int voice)` | Whether child-lock voice restrictions disable this voice |
| `bool appVoiceMuted(int voice, bool forEditor = false)` | Effective playback mute, or editor-facing mute if requested |
| `bool appVoiceFaderMuted(int voice)` | Whether an external fader-controlled voice is in its mute dead zone |
| `bool appMuteNext()` | Current deferred-mute policy flag |
| `void appSetControlVolume(int voice, int volume, int previousVolume)` | Apply the shared live-control volume path; pass valid voice and `0..16` levels |
| `void appStopVoiceAudio(int voice)` | Stop currently sounding sample/poly/mono audio through the shared mute helper; does nothing while `appMuteNext()` is true |
| `ToernVoiceLevel appGetVoiceLevel(int voice)` | Snapshot stored level/mute and volume-reader state |
| `void appRestoreVoiceLevel(int voice, const ToernVoiceLevel &level)` | Restore that snapshot and apply gain/mute behavior |

`ToernVoiceLevel` contains `unsigned volume, mute`, `uint8_t lastVolume`, and `bool volumeOnReader`. Use it when an app temporarily borrows voice levels; it is not a complete voice preset or snapshot of all external-fader state. For controller volume/mute operations that respect physical fader ownership, use the [controller API](./controller-api#voices-volume-and-mutes).

`FilterType` exports these identifiers in order: `NULL_ = 0`, `HCUT`, `LOWCUT`, `REVERB`, `BITCRUSHER`, `DETUNE`, `OCTAVE`, `RES`, `RATE`, `AMOUNT`, `OFFSET`, `SPEED`, `PITCH`, `ACTIVE`, `EFX`, `FILTER_WAVEFORM = 15`. These are stored firmware parameter IDs; meanings and scales vary by voice. Consult [effects](../audio/effects), [synths](../audio/synths), and the implementation in `toern_parameters.ino` before choosing values.

**Filter constraints:** the raw filter array has 15 slots, indices `0..14`. `appSetVoiceFilter` validates the voice but does **not** validate the filter index or value. Never pass `FILTER_WAVEFORM` (`15`) to this setter: waveform uses separate legacy storage mapping in the framework. `appGetVoiceFilter` rejects that index. There is no dedicated public waveform setter; use the framework filter screen rather than accessing private storage.

## Screens, recording, and navigation

| Signature | Behavior |
| --- | --- |
| `void appOpenSampleBrowser(int voice)` | Select sample voice `1..8` and switch to the shared browser |
| `void appOpenFilterScreen(int voice)` | Select a valid voice and open the shared filter screen |
| `void appStartFastRecord(int voice)` | Arm deferred fast recording into sample voice `1..8`; does not synchronously capture a file |
| `void appStopFastRecord()` | Cancel pending start or stop active fast recording |
| `bool appStartScratchRecord()` | Start a FIREWORK scratch take in the preview slot, up to 6 seconds. Playing voices stop and stay silent until the take ends. Returns false if capture cannot start |
| `bool appScratchRecordActive()` | True while that scratch take is capturing |
| `bool appScratchRecordReady()` | True after the take stops and before it is chopped |
| `void appStopScratchRecord()` | Stop the scratch take and keep it for chopping |
| `void appCancelScratchRecord()` | Stop and discard the scratch take |
| `int appChopScratchToVoices()` | Split the kept take at silence and load up to eight slices onto voices 1–8. Each slice starts at the sound and keeps the decay until the sound is quiet. Returns the slice count |
| `void appExitToMenu()` | Compatibility alias for returning to the APPS list and disabling home ownership |
| `void appExitToApps()` | Exit to the APPS list, select the app just left, disable home ownership, and run foreground exit cleanup |
| `void appExitToDraw()` | Explicit grid navigation: disable home and return to DRAW or the previously selected SINGLE context. Built-in app exit controls use `appExitToApps` |
| `void appDisableHome()` | Disable the current home app without navigating |
| `void appOpenMainMenu()` | Open the root menu with APPS selected; does not itself disable the home app |
| `void appRequestRedraw()` | Invalidate the menu's render cache; does not draw/flush the app's LED frame |
| `void appShowFailure()` | Show the framework failure animation without forcing a menu return |

Use `STAY_HOME` when the framework sample/filter screen should return to your app. Treat child-screen entry as a foreground exit, not necessarily a permanent app shutdown. Recording and screen changes retain the framework's locks and resource requirements.

## Transport and song arrangement

| Signature | Behavior |
| --- | --- |
| `bool appIsPlaying()` | Current sequencer play state |
| `void appPlay(bool fromStart = true)` | Request sequencer playback using the framework transport path |
| `void appPause()` | Normal framework pause path, including its existing persistence behavior |
| `void appCancelTransportStart()` | Clear pending bar/four-bar start requests |
| `float appBpm()` | Read the current BPM; no corresponding public app setter |
| `bool appCanPerform()` | Eligibility check: no child lock, image mode, app pause requirement, fast recording, or recording. Not a memory/storage/provider availability check |
| `void appSetSongMode(bool enabled)` | Set song/pattern mode and persist the mode setting |
| `void appSetSongStep(int pos0Based, uint8_t pattern)` | Write RAM arrangement slot `0..63`; caller must restrict pattern to `0..16` |
| `uint8_t appGetSongStep(int pos0Based)` | Read slot; invalid position returns zero |
| `bool appSongModeActive()` | Current song-mode state |
| `int appSongPosition()` | Current arrangement slot, or `-1` when no song position is active |
| `float appMarqueePosition()` | Current shared scrolling-text position |

## Pattern and editor access

`ToernPatternAccess &appPattern()` exposes references to the current working state: `ToernNoteGrid &grid`; `unsigned &edit, &page, &cursor, &step, &stepForUI`; `uint16_t &loop`; and `int &editorPage`. `edit` is the selected edit page, `page` the current page, `cursor` the global x/step cursor, `step` the playback step, and `stepForUI` its display counterpart. `loop` is the loop counter. The working grid can be redirected by a scoped performance operation; it is not always persistent bank storage.

| Signature | Behavior |
| --- | --- |
| `ToernPatternAccess &appPattern()` | Obtain the shared reference view described above |
| `unsigned appPatternWidth()` | Steps per page, normally 32 or legacy 16 |
| `bool appInPatternEditor()` | Current screen is DRAW or SINGLE |
| `void appClearPaint()` | Clear paint/unpaint gesture latches |
| `void appSyncEditorCursor()` | Synchronize relevant editor encoders to shared cursor/edit state when in the pattern editor |
| `void appUpdatePatternLength()` | Recompute the framework's occupied page/length state after edits |
| `void appProtectPatternEdit(bool protect)` | Set the shared paint/unpaint prevention flag; release protection when done |
| `bool appPageMutesEnabled()` | Whether page-pattern mute mode is enabled |
| `void appCopyPageMutes(int fromPage, int toPage)` | Copy page mute state using one-based pages |
| `void appInvalidateGenerationUndo()` | Invalidate the shared generation undo state after replacing/editing generated material |
| `bool appImageModeEnabled()` | Query shared image-paint editor policy |
| `void appSetImageMode(bool enabled)` | Persist image-paint policy and enforce VMOD-off, record-clear FIX, and leaving SINGLE when enabled. Builds without PAINT keep it disabled |

Multi-field note writes must not race playback. Use a short `toern_audio::StateGuard` from `src/toern_audio_runtime.h` around the mutation, or perform the mutation in the appropriate bounded sequencer callback. Do not retain a grid pointer across bank/performance changes. For bulk generation, work in app-owned RAM and publish/swap state in a short guarded transaction; do not hold audio/timer interrupts off through a whole analysis/generation pass. See [performance safety](./performance-and-generation#buffers-timing-and-safety).

## App-owned stereo audio

Include the Teensy Audio headers for concrete stream classes; `toern_app_api.h` only forward-declares `AudioStream`.

| Signature | Behavior |
| --- | --- |
| `void appPrepareStandaloneAudio()` | Pause transport, release framework voices, cancel relevant clock/preview state, and stop SD preview before standalone audio work |
| `bool appConnectStereoOutput(AudioStream &source)` | Reserve the framework's app stereo connections to headphone and USB output; true again for the same source, false if another source owns them or connection fails |
| `void appDisconnectStereoOutput(AudioStream &source)` | Release connections only if this source owns them |

The source must expose channels 0 and 1 and outlive its connections. Release the reservation before destroying the source and when the app permanently exits. The framework provides four connections to its existing output mixers, not a decoder, resampler, audio-block allocation policy, or file browser. Use `APP_FLAG_MUTE_MAIN_BUS` when the normal sequencer bus must be silent. `appPrepareStandaloneAudio` does not reserve output, create a stream, grant exclusive SD access, or automatically restore previous playback on exit. [MP3-PLAY](https://github.com/Soundpauli/toern/blob/main/platformio/apps/backing/README.md) demonstrates the full lifecycle.

## Versioned app preferences

Register `TOERN_APP_PREFERENCES(appVar, version, byteCount, save, load, ready, busy)`
after defining the app. It attaches a `ToernAppPreferences` descriptor to
`ToernApp::preferences`; it does not allocate EEPROM offsets in app code.
Use a stable unique ID of one to four printable non-space characters.

| Callback / field | Contract |
| --- | --- |
| `uint8_t version` | Nonzero payload schema version; incompatible/missing records load defaults |
| `uint16_t size` | Fixed payload size, 1–512 bytes; the shared store holds 1,024 bytes including seven bytes per app record, at most 16 records |
| `void save(uint8_t *bytes)` | Serialize deterministic preferences/enable switches; the host zeroes the fixed-size buffer first. No hardware/input/SD/EEPROM work or state changes |
| `void load(const uint8_t *bytes)` | Restore/validate the fixed-size payload, or defaults when null. Called during early boot and SETS restore; defer hardware work |
| `void ready()` | Optional application hook after kit/audio initialization or complete SETS application; restore home ownership and controls here. Keep transport stopped |
| `bool busy()` | Optional app-owned audio/SD busy query; true defers shared EEPROM and SD settings writes |

The framework polls about every 100 ms and saves only changed records. EEPROM
writes wait for stopped, settled audio; automatic SD backup follows its normal
debounce. ETC → SETS includes app records in SAVE/LOAD/RSTR/DFLT. Missing records
restore defaults; disabled/uncompiled apps retain their stable-ID records.
Do not store pointers, open files, transient held inputs or playback positions.
Musical content and shared voice patches remain in existing kit/pattern files.

| Host dispatcher signature | Behavior |
| --- | --- |
| `bool toernAppCapturePreferences(toern_app_preferences::Store &store)` | Serialize registered app preferences; return whether records changed; preserve records for absent apps |
| `void toernAppRestorePreferences(const toern_app_preferences::Store &store)` | Call each registered load callback with its matching version/size or null |
| `void toernAppPreferencesReady()` | Apply optional ready callbacks after hardware/kit initialization |
| `bool toernAppPreferencesBusy()` | Whether any registered app asks to defer settings IO |

Apps normally register callbacks instead of invoking these host dispatchers.
See [DEMO-BTN](https://github.com/Soundpauli/toern/blob/main/platformio/apps/4demo/README.md)
and [settings presets](../hardware/settings-presets).

## App preferences in existing settings

These functions access the existing 60-byte settings block, not a new allocation
or namespaced key/value store. Use only offsets assigned to your component;
Archived FIRE retains reserved offsets 43–47 for voice, count, size, gravity and color. The current
allocation is defined in `toern_menu.ino`; do not overwrite another setting.

| Signature | Behavior |
| --- | --- |
| `uint8_t appReadSettingsByte(unsigned offset)` | Read allocated offset `0..59`, including a queued write while playing; return zero outside the block |
| `void appWriteSettingsByte(unsigned offset, uint8_t value)` | Save an allocated byte through the existing deferred-EEPROM/settings-backup path. Out-of-range offsets do nothing. Live app state must update immediately; durable EEPROM writes wait until playback permits them |

Use `onSettingsLoaded` to re-read app preferences after boot/preset restore.
`ToernPlayheadHit` contains three `uint8_t` fields: `column`, `row`, `voice`.
Its callback runs in UI context for notes already filtered by the shared editor’s
mute, view and visibility rules. It is not a MIDI or audio interrupt callback;
do not retain its hit-array pointer. See [the archived FIRE example](https://github.com/Soundpauli/toern/blob/main/platformio/apps/fire/README.md)
for preference validation and playhead visualization.
