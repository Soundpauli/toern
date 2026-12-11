# 4Demo — minimal touch instrument

Open **MENU → APPS → 4Demo**. Touch 4 plays channel 13 at its home pitch, C4,
with velocity 127. Each new press triggers one note; holding the pad does not
retrigger it. A pad already held when entering must be released first.
Other touch pads do nothing. Press or hold encoder 4 to return to APPS.

The app pauses the sequencer while active and has no background callbacks.
Notes use channel 13's existing synth patch, tuning, volume, effects and envelope;
they decay/release through the normal audition path rather than following touch
duration. It does not write notes into the pattern or change the patch.

All app code and graphics live here. `enterFourDemo()` initializes held inputs;
`fourDemoTouches()` detects touch-4 presses; `fourDemoButtons()` handles exit and
ignores the launcher button until released. `drawFourDemo()` draws the cyan
`4Demo` title, a white `13C4` label that turns green while touched, and one blue
encoder-4 return indicator, at about 30 FPS. Small displays clip the title.

Framework APIs: `Mode`, `ToernApp`, `TOERN_REGISTER_APP`, `appReadTouch`,
`appSyncTouch`, `appPlayVoice`, `appVoicePitchRow`, `appButtonHeld`,
`appIsPlaying`, `appPause`,
`appExitToApps`, `appClearLeds`, `appDrawText`, `appDrawIndicator`, `appShowLeds`.
It also uses `elapsedMillis` and the shared UI palette. No private framework
globals, audio engine, storage format or new framework functions are introduced.

Build only this app:

```sh
pio run -d platformio -e teensy41-app-4demo
```

The default `teensy41` build includes it. `TOERN_APP_4DEMO=0` removes the entire app;
`teensy41-base` disables it along with the other optional apps.
