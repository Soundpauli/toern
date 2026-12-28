# Browser control patch bay

Build a **Patch Bay** in the existing browser simulator. A patch connects a panel gesture through optional state conditions to an existing instrument action. Try patches on the simulated panel, then install supported patches on the TŒRN so they also work with the browser closed.

## What editing feels like

1. Open **Patch Bay** and choose **Learn Input**. Click encoder 3 on the simulated panel or select **Encoder 3 → Short press** from the input picker. Show the shorthand `0010` alongside the readable label.
2. Drag a cable from the input to a **Mode is** node, select a supported mode, then cable its match output to **Transport → Play**.
3. Use **Test** and press encoder 3. The trace shows the recognized gesture, mode, condition result, and winning action. Switch modes and press again to verify the stock behavior applies there.
4. Save the patch as a named preset. Once device support lands, **Send to device** checks compatibility and shows the active patch separately from the browser draft.

```mermaid
flowchart LR
    I["Encoder 3 short press · 0010"] --> C{"Mode is XY?"}
    C -->|Match| A["Transport · Play"]
    C -->|No match| B["Stock mapping"]
```

`XY` is the example mode. The inspected firmware and simulator sources do not expose a mode by that name. Use an existing supported mode for the first demonstration, then expose XY if it becomes a device mode. The same cable graph works with any supported mode. **Play** requests start once and has no effect if already playing. **Play/Pause** is a separate action.

The canvas has a searchable node palette, a node inspector, and a live trace. Cables are editable by drag or by selecting the source and destination ports. An equivalent rule list supports keyboard editing, conflict review, and dense patches. Show the current stock action beside each edited input so replacing a gesture is an informed choice. Start with stock hints for the supported inputs and expand that coverage during the default-control audit.

## Node catalog

| Node | First release | Follow-on |
| --- | --- | --- |
| Input | Four encoder buttons, five logical touch pads, FN, and supported external panel buttons. Short press, hold, release, and simultaneous chords where the source exposes those gestures. | Encoder turn with signed delta, faders, MIDI, and app-specific inputs. |
| Condition | Active mode, FN held, and transport playing/stopped. Chain conditions for AND. | Active app, selected voice, cursor region, and OR groups when needed. |
| Action | Play, Pause, Play/Pause, and a short list of existing guarded actions such as audition selected voice. Publish the exact list per target. | Fill, channel mute, page/bank selection, mode changes, and bounded multi-action routes. |

Use a chord picker with required and optional held controls. It should express both “exactly E3” and “E3 while T5 is held” without drawing every possible combination. Display physical labels for the selected panel layout. External buttons that firmware already aliases to logical touch roles share those roles unless a target explicitly reports separate sources. Expose currently protected gestures with an explanation in the editor.

## Routing rules

- **Recognize, then route.** Reuse the target's debounce, tap/hold timing, and FN state. Firmware `0010` is a short-release event in encoder order 1–4. A held-control mask is a separate field. A short press, long-hold threshold, and hold release are distinct events.
- **Resolve chords as a single gesture.** Reuse the built-in chord grace period where one exists. For additional chord families, defer only overlapping single-control gestures for a bounded recognition window. When a chord wins, consume its member gestures through release. Capture and test timing with a trace that includes down, up, and hold transitions.
- **Decide once per gesture.** Take a snapshot of mode, modifiers, transport state, and held controls at recognition time. A matching custom route consumes the recognized gesture before its ordinary stock action. A missed condition falls through to stock. Higher-priority custom rules win and the editor flags overlapping rules before activation, with a way to set explicit priority. A refused action reports its guard reason and still consumes the matched gesture.
- **Keep ownership and cleanup intact.** Recording stop, protected confirmation inputs, exclusive-app ownership, and release cleanup retain precedence. Cancel pending gestures on disconnect or input reset. Clear held state and cancel pending gestures before changing the active patch at an input boundary.
- **Bound the work.** v1 graphs are acyclic event routes with one source and one action per compiled rule. Validate typed ports, node parameters, capabilities, priority, and graph size. Compile to fixed-size rule tables indexed by input event, with a cap on candidates per event. Evaluate in the foreground input loop, using existing action APIs for transport and timing. Publish the bounds as device capabilities once measured on Teensy.

## Fit with the existing code

| Area | Integration |
| --- | --- |
| Browser | Add the editor in `tools/sim/src/main.js` and route panel and keyboard input through shared gesture entry points in `tools/sim/src/firmware/device.js`. Its current keyboard and pointer paths each contain mode and hold logic. Extract only the behavior needed for the first routes, and reuse the existing simulated transport and audition methods. |
| Firmware | Encoder snapshots already reach `checkButtons()` → `checkMode()` in `platformio/toern.ino`; touch, external panel, and FN behavior also passes through `toern_touch_input.*`, `toern_control_input.*`, and `toern_fn.ino`. Place routing at the gesture/action boundaries in each path, after ownership and protected handling, before the stock action. Keep hold updates and release cleanup outside the consumable action path. |
| Shared contract | Define stable IDs for inputs, modes, predicates, and actions, plus a capability list and trace fixtures shared by SIM and firmware. Give the editor one versioned graph format with node IDs, settings, cables, layout, and rule priority. Compile it to a smaller, separately versioned device payload. Keep action adapters in each runtime. |
| Device connection | Extend the existing Web Serial client in `tools/sim/src/firmware/sdSerial.js` for capability discovery, upload, readback, and reset. Add patch-specific firmware commands alongside the current serial commands. |

Audit stock controls by mode, gesture, and panel profile as each input family is migrated. Track which stock action each rule overrides, which paths are protected, and which actions are available for remapping. This catalog is how broad coverage grows without a rewrite of every control handler upfront.

## Presets and installation

- Save named graph presets locally in the browser and allow JSON import/export. Keep drafts separate from the active SIM preset so editing a cable never changes live behavior until **Apply**.
- Store the device's active payload as a separate versioned SD file. Stage uploads, validate the entire payload against firmware capabilities, verify the saved data, and activate it atomically at a safe input boundary. Retain the last valid preset on a failed transfer. Load stock controls on boot if the stored preset is missing or invalid.
- Expose **Restore stock controls** on the device through a reserved recovery gesture chosen during the hardware audit. Provide the same reset in the simulator and over USB. Browser graph files carry the visual layout and remain portable across compatible targets.

## Build order and acceptance

| Milestone | Work and completion check |
| --- | --- |
| 1. Browser vertical slice | Add the canvas, real cable editing, gesture picker, mode condition, transport action, and route trace. Demonstrate encoder 3 short press → Play in a supported mode using both panel and keyboard. It fires once and preserves the stock action in other modes. Save, reload, and edit the preset. |
| 2. Chords and broader inputs | Add Learn Input, touch and external panel sources, mixed chords, holds, conflict handling, and keyboard rule editing. Test exact and modifier matches, down/up ordering, FN held at press versus release, overlapping chord vs. single, disconnect, and mode changes during a gesture. Verify stock touch-fill and fast-record arbitration. |
| 3. Device install | Add the firmware evaluator, capability handshake, transactional preset storage, and recovery. Replay identical vectors on both runtimes and compare matched rule and action outcomes. Test on Teensy with an empty patch, an active patch, an interrupted upload, and a restart with USB disconnected. Measure input latency and playback/recording timing against stock under load. |
| 4. Expand the catalog | Audit remaining modes and controls, expose guarded actions in batches, then add value routes for turns/faders and new source families. Ship a stock mapping reference and templates as coverage expands. |

The first device release is ready when a patch can be wired and tested in the browser, installed and used offline, and restored to stock directly on the hardware.
