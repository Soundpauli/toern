# REMOTE — A second TŒRN as an encoder/touch controller

Both units enable REMOTE: the instrument is **MAIN**, the controller is
**CONTROLLER**. Connect MAIN's USB-HOST port to CONTROLLER's normal USB device port.
Both need firmware containing this app with the standard USB MIDI/Audio/Serial
configuration. Only encoder turns/buttons and the five touch pads are linked;
no notes, clock, audio, files, patterns, display or LED colors are transferred.

## Controls

Open **MENU → APPS → REMOTE** on both units. While OFF, turn physical encoder 2
to choose MAIN or CONTROLLER. Press encoder 3 to switch ON/OFF. Role selection is
locked while enabled. Encoder 4 or touch 1 exits settings to APPS.

- **MAIN:** enabling returns to the normal instrument view. Reception continues across stock
  screens and other apps, including exclusive apps such as MP3-PLAY. CONTROLLER
  controls the current MAIN screen; its physical controls also remain usable.
  Reopen REMOTE to switch OFF.
- **CONTROLLER:** enabling stops local playback, silences local sound and forwards
  all four encoders (turns, presses, holds, held turns) and all five touch pads.
  Its display is black apart from the two dim intro waves; no role/status text or local action indicators are drawn. Touch 1 and long encoder-4 holds belong to MAIN. To exit locally, **hold all
  four encoder buttons together for two seconds**. This switches OFF and returns
  to APPS. Individual controls are forwarded until this escape completes.
- **MAIN status:** reopen REMOTE on MAIN to inspect WAIT/LINK (enabled without/with a live peer). Release all controls on
  connection or reconnection before using them. CONTROLLER waits for its entry controls to be released before forwarding them, without blocking the HELLO/ACK exchange. NOHOST means the build omits
  USB-host hardware support; CONTROLLER still works.

The host starts after the existing eight-second startup window. Its shared,
single MIDI driver supports one attached MIDI device at a time: the second
TŒRN or NOVATION's supported Launchpad. Adding a hub does not add MIDI drivers.

## App-owned functions and graphics

| Source/function | Responsibility |
| --- | --- |
| `app.cpp` | Independently compiled app entry point. |
| `toern_app_remote.ino`: `remoteSetEnabled()`, `remoteEnter()`, `remoteLeave()` | Role, enable state, CONTROLLER audio/input ownership and lifecycle. |
| `remoteConfigureEncoders()`, `remoteButtons()` | Role/enable/exit UI, entry-hold protection and relative CONTROLLER counters. |
| `remoteControllerLoop()`, `remoteDeviceSend()` | CONTROLLER input snapshots, private USB SysEx, acknowledgments and local escape. |
| `remoteMainLoop()` | Device/protocol filtering, input injection and disconnect/lease release through the framework's early `onInputLoop` hook. |
| `remoteDraw()` | Role/status setup screen and active CONTROLLER waves-only screen. Yellow encoder 2 selects role while OFF; encoder 3 toggles enablement; blue encoder 4 exits settings. Active CONTROLLER uses only the intro waves on black, with encoder LEDs off. Text clips on narrow displays. |
| `remoteSave()`, `remoteLoad()`, `remoteReady()` | Versioned two-byte role/enable preferences. |
| `remote_protocol.h`: `encode()`, `decode()`, `Receiver` | Fixed-size frame validation, sessions, sequence tracking, cumulative turns and reconnect baseline. |

All graphics use framework text/indicator primitives; no new bitmap or audio
assets, sample slots or application-specific core menu entries are added.

## Framework APIs used

| API | Use |
| --- | --- |
| `ToernApp`, `TOERN_REGISTER_APP`, `onInputLoop` | Registration and bounded control polling before stock input, including exclusive app loops. |
| `EXCLUSIVE_LOOP`, `OWN_TOUCH_PADS`, `CUSTOM_TOUCH1`, `PAUSE_SEQUENCER`, `MUTE_MAIN_BUS` | CONTROLLER owns controls and suppresses local sequencing/audio. |
| `appUsbMidiHostService()`, `appUsbMidiHostPort()`, `appUsbMidiHostAvailable()` | Shared USBHost/USBHub/MIDI driver and recognized-device access. |
| `appInjectPanelButtons()`, `appInjectPanelTouches()`, `appInjectPanelTurn()`, `appReleasePanelInput()` | Merge synthetic panel inputs with physical controls/FN/button handlers. |
| `appPhysicalPanelButtons()`, `appReadTouch()`, `appSyncTouch()`, `appGetEncoder()`, `appSetEncoder()`, `appSetEncoderRange()`, `appButtonHeld()`, `appButtonWas()` | Read the CONTROLLER panel and run setup controls. |
| `appPrepareStandaloneAudio()`, `appRefreshAudioRouting()` | Stop CONTROLLER playback/preview and apply/restore its muted main bus. |
| `appClearLeds()`, `appDrawText()`, `appDrawIntroWaves()`, `appDrawIndicator()`, `appShowLeds()` | App-owned UI. |
| `appExitToApps()`, `appExitToDraw()`, `toernActiveApp()`, `toernLaunchApp()` | Exit navigation and restoration. |
| `TOERN_APP_PREFERENCES` | Role/enablement survive reboot, settings snapshots and ETC → SETS. Restored MAIN runs in the background; restored CONTROLLER reenters controller mode. Connections, held inputs and counters are transient. |
| Teensy `usbMIDI`, `MIDIDeviceBase` | Device-side and shared host-side USB MIDI. Ordinary musical messages are ignored. |

## Protocol and recovery

Cable 0 carries private noncommercial SysEx: `F0 7D T O E R N 01 command
session-low session-high payload F7`. HELLO, ACK and BYE frames are 12 bytes;
STATE is 23 bytes (seven-bit sequence, button/touch masks, four 14-bit cumulative
encoder counters). CONTROLLER sends HELLO every 100 ms. While acknowledged, input changes send STATE immediately in the same polling pass, with a 20 ms heartbeat when unchanged. Encoder counters recenter only near hardware limits, avoiding I²C writes on each detent. MAIN services the host at 1 ms cadence; its physical input polling and USB transfers still determine end-to-end latency. Already-debounced touch states are injected without another debounce delay on MAIN. MAIN requires the standard Teensy VID/PID and this exact
versioned protocol, and never sends Launchpad configuration to a TŒRN.

Invalid frames, repeats, out-of-order sequences and other sessions are rejected.
Cumulative counters tolerate missing snapshots; implausible jumps rebase without
moving controls. New sessions rebase and require neutral buttons/touches.
Disconnect, BYE, disable or 750 ms without valid state releases injected holds
and pending turns without clearing physical holds. Receive budgets count USB-MIDI
packets, including incomplete SysEx fragments: a false library `read()` does not
mean an empty queue. All USB/input work is bounded
and runs outside audio/timer interrupts.

Build `teensy41` or standalone `teensy41-app-remote`. `TOERN_APP_REMOTE=0` omits
the app. `TOERN_USB_HOST=0` retains CONTROLLER without the host driver (MCP/no-USB-host
profiles). The unrelated `TOERN_REMOTE_CONTROL` flag controls the computer/MCP
serial remote, not this app.

`_debug/tests/test_remote_app.py` checks protocol, transport, roles, input
composition, recovery, escape and preferences. `test_app_builds.py` checks linked
app isolation. These do not replace testing two physical TŒRNs and their cable.
