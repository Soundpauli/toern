# PONG — bouncing note retriggers

PONG owns its settings screen, ball physics, collision/retrigger policy and rainbow
tail. Launch it only from **MENU → APPS → PONG**. Encoder 3 selects OFF (`0`) or
speed `1..99`; press it to toggle while retaining the last speed. Encoder 4 or
touch 1 returns to the APPS list. PONG remains enabled in DRAW until turned off; its
session enable/speed state is not persisted across reboot.

The ball bounces around the selected edit page. Only cells belonging to muted,
enabled voices act as obstacles and retrigger their stored notes. Unmuted normal
sequencer playback remains untouched. PONG resets outside DRAW, including SINGLE,
and does not run in exclusive-loop apps.

| App-owned function / source | Behavior |
| --- | --- |
| `enterPongApp()` / `syncPongApp()` | Synchronize speed controls and reset ball history |
| `drawPongApp()` | Cyan title, OFF/speed value, state/speed and blue return indicators, about 30 FPS |
| `pongAppButtons()` / `pongAppTouches()` | Entry-release guard, toggle and return gestures |
| `pongEditorLoop()` / `pongEditorDraw()` | Extend the shared editor through generic app callbacks |
| `pong_engine.ino.h` | Own initialization/reset, discrete velocities, path collision checks, angle changes after ten note collisions, four-point HSV tail and white ball |

APIs: `ToernApp`, `Mode`, `TOERN_REGISTER_APP`, encoder/touch/button helpers,
`appExitToApps`, LED/text/indicator helpers, `appMatrixWidth`, `appMatrixHeight`,
`appPattern`, `appVoiceDisabled`, `appVoiceMuted`, `appTriggerGridNote`,
`appInPatternEditor`, and `appControllerIsSingleMode`. Uses Arduino `random`,
`millis`, `elapsedMillis`, and FastLED `CRGB`/`CHSV`.

The framework owns only grid audition and generic editor-overlay dispatch. The
app draws into the existing frame without flushing in its overlay callback.
There is no app-specific PONG engine or settings screen in the core UI/menu.

Build only this app: `pio run -d platformio -e teensy41-app-pong`.
`TOERN_APP_PONG=0` removes the complete engine, state, screen and registration.

## Saved preferences

The ON/OFF state and exact ball update interval survive reboot and ETC → SETS preset/backup restore. OFF retains the saved speed for the next enable. Factory default is OFF with a 70 ms interval. Payload: three bytes, version 1.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.
