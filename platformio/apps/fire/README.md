# FIRE — playback particle visualizer

Launch **MENU → APPS → FIRE**. The app owns the full settings screen, preferences,
particle state and renderer. It adds sideways embers to audible notes on the
visible playback column, preserving voice colors, the clear playhead, and the
existing DRAW/SINGLE/AGEN visibility rules.

| Control | Action |
| --- | --- |
| Encoder 1 | Particle size, 1–4 |
| Encoder 2 | Particle count, 1–25 |
| Encoder 3 turn | Selected voice: OFF, ALL, samples 1–8, synths 11/13/14 |
| Encoder 3 press | Cycle voice → gravity (0–8) → white/voice-color blend (0–8) |
| Encoder 4 or touch 1 | Return to APPS; animation remains enabled for the grid |

The settings screen introduces an orange FIRE label, numeric controls,
gravity/color preview bars and four encoder indicators. Narrow displays show the
last edited control’s label and value so every value fits without overlap. The animation uses a fixed pool
of 25 particles, fading voice-colored cores, sideways trails and size-dependent
neighbors; it does not allocate memory or alter notes/audio.

| App-owned function/source | Responsibility |
| --- | --- |
| `loadFireSettings()` / `firePreference()` | Read/validate existing preferences and reload on settings restore |
| `enterFireApp()` / `syncFireFocus()` / `syncFireControls()` | Initialize controls, switch encoder-3 ranges, and save edits |
| `drawFireApp()` in `fire_display.ino.h` | Draw the entire settings screen and indicators |
| `fireAppButtons()` / `fireAppTouches()` | Entry-release guard, focus switching and return gestures |
| `fireEditorLoop()` | Clear suspended/stopped animation state |
| `firePlayheadDraw()` | Detect fresh visible columns/pages, filter selected voices and render particles |
| `fire_engine.ino.h` | `FireFly`, clear/count/oldest-slot/trim helpers, spawning, gravity, fading, color and pixel rendering |

APIs: `ToernApp`, `Mode`, `ToernPlayheadHit`, registration and palette; encoder,
button and touch helpers; matrix dimensions, LED/text/indicator drawing,
`appVoiceColor`, `appIsPlaying`, `appInPatternEditor`, and `appExitToApps`.
`onPlayheadDraw` receives the shared editor's already filtered visible notes;
`onSettingsLoaded` reloads preferences. `KEEP_PERFORMANCE` lets the screen coexist
with AGEN. It uses FastLED color/blend operations and Arduino timing primitives.

`appReadSettingsByte` / `appWriteSettingsByte` preserve FIRE's assigned legacy
offsets 43–47 (voice, count, size, gravity, color). Writes defer while playing;
reads include queued values. Existing settings backups/presets continue to work,
and restoring a preset updates the active app controls. Do not reuse these bytes
for another app's preferences.

Build only FIRE: `pio run -d platformio -e teensy41-app-fire`.
`TOERN_APP_FIRE=0` removes its UI, registration, preferences state and particle
engine. Host check: `python3 _debug/tests/test_fire_app.py`.

## Saved preferences

Voice/OFF enablement, level, size, gravity and colour already use global settings bytes 43–47. All survive reboot and are included in ETC → SETS presets and automatic backup; no duplicate app record is needed. Particle positions and settings-screen focus remain transient.
