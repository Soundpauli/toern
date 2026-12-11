# PAINT — image paint settings

PAINT owns the image-paint settings screen and input handling. Launch it only from
**MENU → APPS → PAINT**. Encoder 3 turns image painting OFF/ON or toggles it on a
short press; encoder 4 or touch 1 returns to the APPS list. Opening the app
does not toggle the setting. The setting persists across reboot.

Image painting uses the framework's shared grid editor: empty cells use the brush,
painting occupied cells cycles sample voices/colors, and the background is black.
Enabling it forces VMOD off, locks record-clear to FIX, and leaves SINGLE mode.
Those constraints remain in the shared editor rather than being duplicated here.

| App-owned function | Behavior |
| --- | --- |
| `enterImageApp()` | Synchronize encoder position and held inputs on entry |
| `syncImageApp()` | Apply encoder changes through the framework image-mode API |
| `drawImageApp()` | Draw cyan PAINT title, green ON/red OFF value, encoder-3 state indicator and blue encoder-4 return indicator, at about 30 FPS |
| `imageAppButtons()` / `imageAppTouches()` | Entry-release guard, toggle and return gestures |

APIs: `ToernApp`, `Mode`, `TOERN_REGISTER_APP`, `appImageModeEnabled`,
`appSetImageMode`, `appSetEncoder`, `appGetEncoder`, `appButtonHeld`, `appReadTouch`,
`appSyncTouch`, `appExitToApps`, `appClearLeds`, `appDrawText`, `appDrawIndicator`,
and `appShowLeds`. Uses `elapsedMillis` and the shared UI palette. It introduces
no private audio engine or persistent file format.

Build only this app: `pio run -d platformio -e teensy41-app-img`.
`TOERN_APP_IMG=0` removes its registration/UI and prevents a stored PAINT setting
from enabling the shared image editor in that build.

## Saved preferences

PAINT enablement already uses global settings byte 42. It survives reboot and is included in ETC → SETS presets and automatic backup; no duplicate app record is needed.

Displayed app names are independent of stable firmware IDs, source folders and build flags; those remain unchanged so existing preferences and build profiles keep working.
