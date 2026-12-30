---
title: Performance and generation
description: Complete performance-provider and shared pattern-generation interfaces, with timing and buffer rules.
---

# Performance and generation

Use the performance interface for a live engine that supplies output to the sequencer. Use generation primitives for note analysis, placement, and page continuation. An app can use generation without registering a performance provider, as AUTOGEN does.

```cpp
#include "toern_app_api.h"          // includes performance and note types
#include "toern_app_generation.h"   // optional shared generation primitives
```

## Performance provider

`ToernPerformance` is a table of callbacks declared in `toern_app_performance.h`. The app owns the implementation, musical policy, and storage. Register a static instance once with `appRegisterPerformance`. Registration requires `active`, permits the same pointer again, and rejects a different provider while one is registered. There is no unregister/replacement API. In the full firmware, AGENT occupies this slot; use a profile without AGENT when developing a replacement.

### Every provider callback

Leave unused fields null. Callback arguments use the same voice, page, and step conventions as the [core API](./api-reference#data-and-indexing).

| Field / function-pointer signature | Provider responsibility |
| --- | --- |
| `bool (*active)()` | Required. Report whether the performance is enabled; must be cheap and safe on playback paths |
| `bool (*viewingOutput)()` | Whether the editor is currently showing generated output |
| `void (*toggleView)()` | Switch between editable source and output views |
| `ToernNoteGrid (*outputGrid)()` | Return the live playback grid; stable and non-null while active |
| `ToernNoteGrid (*editableGrid)()` | Return the editable/recording source grid |
| `unsigned (*outputPage)()` | Current one-based output page |
| `unsigned (*recordStep)(unsigned step)` | Map a playback step to an editable-grid step |
| `void (*focusEditPage)()` | Move source editing focus to an appropriate page |
| `void (*clearSource)(unsigned channel)` | Clear this source channel according to the provider's policy |
| `unsigned (*volume)(int channel)` | Return effective performance volume, `0..16` |
| `void (*manualVolume)(int channel, unsigned volume)` | Apply/remember a manual override |
| `bool (*muted)(int channel)` | Report provider mute policy |
| `void (*setMute)(int channel, bool muted)` | Apply provider mute policy |
| `void (*prepareStep)()` | Bounded preparation at the start of a playback step |
| `void (*advanceStep)()` | Bounded advancement after step playback |
| `void (*stop)()` | Disable performance and restore borrowed shared state |
| `bool (*statusVisible)()` | Whether the framework should draw the provider status |
| `void (*drawStatus)()` | Draw status into the shared LED buffer from UI context |
| `void (*drawPages)()` | Draw provider-specific page indicators from UI context |
| `void (*printState)()` | Print the provider's diagnostic/remote state |
| `uint8_t (*generationRole)(uint8_t channel)` | Map a channel to the shared generator's role-channel convention; identity mapping is valid |

### Every performance function

These are both the host's provider bridge and available operations for an app that intentionally interacts with the running provider. Do not manually call timer/render dispatchers as a substitute for registering callbacks.

| Signature | Behavior and fallback |
| --- | --- |
| `bool appRegisterPerformance(const ToernPerformance *provider)` | Reserve the single provider slot; false for null, missing `active`, or another provider |
| `bool appPerformanceActive()` | Provider exists and `active()` returns true |
| `bool appViewingPerformance()` | Active provider reports output view; otherwise false |
| `void appTogglePerformanceView()` | Dispatch `toggleView` only while active |
| `ToernNoteGrid appPerformanceGrid()` | Active provider's output grid, otherwise current framework working grid |
| `ToernNoteGrid appEditableGrid()` | Active provider's editable grid, otherwise current framework working grid |
| `unsigned appPerformancePage()` | Provider page, otherwise current edit page |
| `unsigned appRecordStep(unsigned step)` | Provider mapping, otherwise unchanged input step |
| `void appFocusEditPage()` | Dispatch active provider focus callback |
| `void appClearPerformanceSource(unsigned channel)` | Dispatch active provider source-clear callback |
| `unsigned appPerformanceVolume(int channel)` | Provider level, otherwise stored voice level for `1..14`, or zero for an invalid channel |
| `void appPerformanceManualVolume(int channel, unsigned volume)` | Dispatch active provider manual-volume callback; otherwise no action |
| `bool appPerformanceMuted(int channel)` | Active provider mute callback, otherwise false. Use `appVoiceMuted` to query overall framework mute state |
| `void appPerformanceSetMute(int channel, bool muted)` | Dispatch active provider mute setter; otherwise no action |
| `void appPerformancePrepareStep()` | **Host timer dispatcher** for `prepareStep` |
| `void appPerformanceAdvanceStep()` | **Host timer dispatcher** for `advanceStep` |
| `void appStopPerformance()` | Dispatch `stop` only while active; the provider must actually disable itself |
| `bool appPerformanceStatusVisible()` | Active provider has a true visibility callback |
| `void appDrawPerformanceStatus()` | **Host UI dispatcher:** draw only while status is visible |
| `bool appDrawPerformancePages()` | **Host UI dispatcher:** true when an active provider supplied a page renderer, otherwise false |
| `void appPrintPerformanceState()` | Dispatch registered provider diagnostics even if inactive; otherwise print `{"active":false}` |
| `uint8_t appPerformanceGenerationRole(uint8_t channel)` | Dispatch registered role mapping even if inactive; otherwise return channel unchanged |
| `bool appPatternStorageReady()` | No conflicting pattern-family/page-copy/write/selection/switch work is pending; not a general SD health or free-space check |
| `bool appQueueFill(int channel)` | Request a one-page auto-owned fill. Requires playing, an unmuted/enabled channel `2..5`, and no running/pending fill there; false otherwise |
| `void appCancelFills()` | Cancel fills marked auto-owned; does not cancel unrelated manual fills |

Where a callback is null, its function uses the listed fallback/no-op behavior. Returning null from an implemented grid callback is not the same as omitting it: the bridge does not validate the returned buffer.

## Buffers, timing, and safety

Allocate complete note buffers with the expected `[APP_PATTERN_COLUMNS][APP_PATTERN_ROWS + 1]` shape. A provider may expose separate source and output buffers, but must keep every published buffer alive while the sequencer/editor can access it. Registration alone does not allocate buffers, check memory, or copy data.

`prepareStep`, `advanceStep`, and any grid, active, mute, volume, or mapping callback reachable during playback must be bounded and safe in timer context. Do not allocate/free memory, use SD, print diagnostics, perform I²C/USB transactions, delay, or flush LEDs there. Build large results incrementally in foreground/background work and publish prepared state at a safe boundary. Audio-stream processing has the same real-time constraints.

Two small helpers are available when an advanced app needs a shared-state transaction:

| Header / helper | Purpose |
| --- | --- |
| `src/toern_audio_runtime.h`: `toern_audio::StateGuard` | RAII guard that saves/disables playback PIT and software audio-update IRQs, then restores their prior enable states. Keep its lifetime very short; it does not mask every interrupt or provide SD locking |
| `src/toern_note_scope.h`: `ToernNoteScope<Grid>` | RAII pointer redirection: save a grid slot, assign a target, and restore on scope exit only if the slot still holds that target. A bank switch that replaces the slot while the scope is open stays in place. It provides no synchronization by itself |

For example, the following writes one cell in the **current working grid** without exposing a partial five-byte note to playback:

```cpp
#include "src/toern_audio_runtime.h"

static void putKickOnStepOne() {
  {
    toern_audio::StateGuard guard;
    appPattern().grid[1][2] = Note{
      1, APP_DEFAULT_VELOCITY, 100, 1, NOTE_MIDI_PITCH_NONE
    };
  }
  appInvalidateGenerationUndo();
  appUpdatePatternLength();
}
```

This mutates shared state; it is not an app-private pattern. Check the intended editing/performance/storage context before invoking it. For app-owned scratch generation, redirect `appPattern().grid` with a scoped helper and appropriate synchronization, then restore it. Do not leave a global grid pointing at stack memory or hold interrupts disabled during a full generation pass. Study [AGENT's provider and workspace lifecycle](https://github.com/Soundpauli/toern/blob/main/platformio/apps/agen/README.md) before implementing live buffer publication.

## Generation API

All ten functions below are declared in `toern_app_generation.h`. They use the current working note grid, including a scoped scratch grid if supplied by an app. They do not allocate a private pattern, create app UI, persist changes, or implement an app's undo workflow.

| Signature | Behavior |
| --- | --- |
| `bool companionChannelSupported(uint8_t channel)` | Whether the mapped channel has a known shared musical role |
| `int companionEffectivePages()` | Capacity supported by current page width, capped by the framework page limit |
| `int companionPitchClassForRow(uint8_t channel, int row)` | Pitch class for this voice/row under shared tuning rules |
| `CompanionContext analyzeCompanionContext(int firstPage, int lastSourcePage, int focusPage, uint8_t excludeChannel)` | Analyze source range and focus page, omitting a channel's contribution |
| `void clearCompanionPage(int page)` | Clear all voices on this one-based page of the working grid |
| `CompanionHarmony companionMakeHarmony(const CompanionContext &ctx, int variation)` | Derive shared key/scale and four-slot harmonic context |
| `CompanionGroove companionMakeGroove(const CompanionContext &ctx, int page, int variation)` | Derive groove choices for a page/variation |
| `void generateCompanionChannelPage(int page, uint8_t channel, const CompanionContext &ctx, const CompanionHarmony &harm, const CompanionGroove &groove, int variation)` | Generate a channel's page using the shared role-based rules |
| `bool companionPlaceCellLimited(unsigned step, int preferredRow, uint8_t channel, int velocity, uint8_t probability, uint8_t condition, uint8_t midiPitch)` | Place a note with collision handling and per-channel polyphony limits; false when no permitted placement is available |
| `void evolveCompanionChannelFromBase(int srcPage, int dstPage, uint8_t channel, int arcRole, bool isFinalPage, const CompanionContext &ctx, const CompanionHarmony &harm, int variation)` | Evolve a source channel/page into a destination using phrase-arc rules |

Validate pages against `companionEffectivePages()`, global steps against `1..256`, rows against `1..16`, supported channels, velocity `0..127`, probability `0..100`, and MIDI-pitch/condition encodings before calling. In particular, placement reads the grid at the supplied step before any app-level bounds check. Its generation limits allow up to three notes per step for channel 11 and one per step for each other supported channel; these are generator policy limits, not the sample engine's full polyphony specification. Phrase roles for `arcRole` are `0` subtle groove variation, `1` response, `2` lift/development, `3` turnaround/fill. `variation` influences the algorithm's choices; it is not a promise of an arbitrary musical style or a complete random seed.

### Generation data types

Types come from `src/toern_build_types.h` through the generation header. Include the app API first for Arduino and integer definitions.

| Type | Available data |
| --- | --- |
| `CompanionRole` | `Kick`, `Snare`, `ClosedHat`, `Clap`, `Tom`, `Bass`, `Keys`, `VocalsPad`, `Unknown` |
| `CompanionContext` | Sixteen-phase `stepWeight`, `stepVelocity`, `kickWeight`, `snareWeight`, `clapWeight`, `hatWeight`, `tomWeight`, `bassWeight`, `harmonicWeight`; `rowWeight[17]`, `pitchClassWeight[12]`, `barPitchClassWeight[4][12]`, `barBassPcWeight[4][12]`; per-channel `channelHomeRow`, `channelMeanVel`, `channelHitCount` arrays of size 16; `kickMask16`, `snareMask16`, `bassMask16`, `harmonicMask16`; `syncopationScore`, `totalWeight`, `sourcePages`, `rootRow`, `isMinor`, `empty` |
| `CompanionHarmony` | `rootPc` (`0..11`), `isMinor`, `degree[4]`, `chordRootPc[4]`, `barHasContext[4]` |
| `CompanionGroove` | `hatPulses`, `hatRotation`, `clapPulses`, `clapRotation`, `tomRotation`, signed `snareShiftA`, `snareShiftB`, `secondHalfShift`, and `secondHalfRotation` |

Treat analysis results as shared algorithm inputs rather than persistent file formats. [AUTOGEN](https://github.com/Soundpauli/toern/blob/main/platformio/apps/auto/README.md) is the simpler reference for source-range selection, scratch generation, and publishing page continuations.
