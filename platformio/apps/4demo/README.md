# DEMO-BTN — minimal touch instrument

Open **MENU → APPS → DEMO-BTN** and turn or press encoder 3 to switch ON/OFF
(OFF by default; last state restored at boot). Press/hold encoder 4 or touch 1 to return to APPS. ON stays enabled when
leaving the app screen, so you can return to the stock grid, menus and controls.

While ON, touch 4 plays channel 13 at its home pitch, C4,
with velocity 127. Each new press triggers one note; holding the pad does not
retrigger it. A pad already held when enabling or resuming must be released first.
Only touch 4 is reserved from stock actions while ON; other stock pads, encoders,
transport and drawing remain available outside the app's settings screen.
Turning OFF restores stock touch 4 after release. Another foreground app takes
priority: DEMO-BTN suspends its note trigger and pad reservation until that app exits.

The app runs through `onBackgroundLoop` and never pauses the sequencer. Opening
its controls also preserves an active performance provider. `appTriggerVoice`
plays the note without changing the selected stock voice or cursor.
Notes use channel 13's existing synth patch, tuning, volume, effects and envelope;
they decay/release through the normal audition path rather than following touch
duration. It does not write notes into the pattern or change the patch.

All app code and graphics live here. `enterFourDemo()` initializes held inputs
and controls; `syncFourDemo()` applies ON/OFF changes. `fourDemoRunsHere()` checks
enabled state and foreground priority; `fourDemoTouchMask()` reserves pad 3
(human touch 4) using the host's generic `onTouchMask` callback.
`fourDemoTouches()` detects press edges from foreground/background ticks;
`fourDemoButtons()` handles toggle/exit and ignores the launcher button until
released. `drawFourDemo()` draws the cyan `DEMO-BTN` title, green ON/red OFF value,
one encoder-3 state indicator and one blue encoder-4 return indicator, at about
30 FPS. It draws nothing over the stock UI in the background. Small displays
clip the title.

Framework APIs: `Mode`, `ToernApp`, `TOERN_REGISTER_APP`, `appReadTouch`,
`appTriggerVoice`, `appVoicePitchRow`, `appButtonHeld`, `appGetEncoder`,
`appSetEncoder`, `toernActiveApp`,
`appExitToApps`, `appClearLeds`, `appDrawText`, `appDrawIndicator`, `appShowLeds`.
It also uses `elapsedMillis` and the shared UI palette. No private framework
globals, audio engine or storage format are introduced. The generic framework
adds nonselecting voice audition and optional background touch reservation;
DEMO-BTN's enable state, gestures and UI remain in this folder.

Build only this app:

```sh
pio run -d platformio -e teensy41-app-4demo
```

The default `teensy41` build includes it. `TOERN_APP_4DEMO=0` removes the entire app;
`teensy41-base` disables it along with the other optional apps.

## Saved preferences

The ON/OFF state survives reboot and participates in ETC → SETS SAVE, LOAD, RSTR and DFLT. Factory default is OFF. Restoring ON keeps touch 4 reserved and waits through startup/input settling; it does not start transport. Payload: one byte, version 1.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.

Displayed app names are independent of stable firmware IDs, source folders and build flags; those remain unchanged so existing preferences and build profiles keep working.

`menuOrder=32767` places DEMO-BTN last in APPS.
