#pragma once

#ifndef TOERN_APP_LOOPER
#define TOERN_APP_LOOPER 1
#endif

#ifndef TOERN_APP_SCRIBE
#define TOERN_APP_SCRIBE 0
#endif

#ifndef TOERN_APP_MIDIMAP
#if defined(TOERN_USB_HOST) && !TOERN_USB_HOST
#define TOERN_APP_MIDIMAP 0
#else
#define TOERN_APP_MIDIMAP 1
#endif
#endif

#ifndef TOERN_APP_TUNE
#define TOERN_APP_TUNE 0
#endif

// Default firmware includes AGENT, KITTY, NOVATION, MIDIMAP, REMOTE and LOOPER.
// Other available apps are opt-in through their TOERN_APP_* flags.
// teensy41-base explicitly disables them; every TOERN_APP_* flag accepts 0/1.

#ifndef TOERN_APP_REMOTE
#define TOERN_APP_REMOTE 1
#endif

#ifndef TOERN_APP_4DEMO
#define TOERN_APP_4DEMO 0
#endif

// One host controller is shared by hardware apps. Device-side REMOTE also works
// in builds that explicitly omit USB-host support.
#ifndef TOERN_USB_HOST
#define TOERN_USB_HOST (TOERN_APP_LAUNCHPAD || TOERN_APP_REMOTE || TOERN_APP_MIDIMAP)
#endif

#ifndef TOERN_APP_FIRE
// Archived .bak sources are excluded from all firmware builds.
#define TOERN_APP_FIRE 0
#endif

#ifndef TOERN_APP_IMG
#define TOERN_APP_IMG 0
#endif
#ifndef TOERN_APP_PONG
#define TOERN_APP_PONG 0
#endif
#ifndef TOERN_APP_FIREWORK
#define TOERN_APP_FIREWORK 0
#endif

// =============================================================================
// Toern Compile-Time App Selection Config
// =============================================================================
// Override any flag via PlatformIO `build_flags` (e.g. `-D TOERN_APP_TCHY=0`)
// or from the firmware.toern.live build wizard to compile only the apps you
// want into the base firmware.
// =============================================================================

#ifndef TOERN_APP_TCHY
#define TOERN_APP_TCHY 1
#endif

#ifndef TOERN_APP_BACK
#define TOERN_APP_BACK 0
#endif

#ifndef TOERN_APP_SONG
#define TOERN_APP_SONG 0
#endif

#ifndef TOERN_APP_AGEN
#define TOERN_APP_AGEN 1
#endif

#ifndef TOERN_APP_AUTO
#define TOERN_APP_AUTO 0
#endif

#ifndef TOERN_APP_LAUNCHPAD
  #ifdef TOERN_LAUNCHPAD_HOST
    #define TOERN_APP_LAUNCHPAD TOERN_LAUNCHPAD_HOST
  #else
    #define TOERN_APP_LAUNCHPAD 1
  #endif
#endif

// Keep legacy TOERN_LAUNCHPAD_HOST flag synced with TOERN_APP_LAUNCHPAD.
#if !TOERN_APP_LAUNCHPAD
  #undef TOERN_LAUNCHPAD_HOST
  #define TOERN_LAUNCHPAD_HOST 0
#elif !defined(TOERN_LAUNCHPAD_HOST)
  #define TOERN_LAUNCHPAD_HOST 1
#endif
