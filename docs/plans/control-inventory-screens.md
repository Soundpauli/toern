# Stock controls by screen and app

Companion to the [stock control inventory](control-inventory.md). E1–E4 are left to right, and T1–T5 are touch pads. A click is a short release unless marked **down**. App callbacks that inspect individual encoder digits can run with other buttons held. Their order and entry-hold lockouts are part of the stock behavior.

## File, transport, and edit screens

| Screen | E1 turn | E2 turn | E3 turn | E4 turn | Button and touch bindings |
| --- | --- | --- | --- | --- | --- |
| PATTERN / FILE | — | — | Sound settings with load, reset to on when slot changes | NEW, autosave, numbered slot | E1 loads or enters NEW. E2 saves a numbered slot. FN+E2 requests delete on a numbered slot. E4 exits to DRAW. T2 returns to remembered grid context. |
| PATTERN or browser confirmation | — | — | — | Cancel / accept | E4 confirms selection. T2 cancels. |
| NEW | — | Pattern length for nonblank genre | Blank / style selection | — | E1 generates or initializes. E4 returns to FILE at NEW. T2 cancels to DRAW. |
| KIT / PACK | — | — | — | Kit slot | E1 loads, E2 saves, FN+E2 requests delete, E4 exits to DRAW. T2 returns to remembered grid context. |
| SMP | Start seek / trim on a file | End seek / trim on a file | — | Combined folder and file list | E1 click or hold manually previews a file (SYNC while playing uses synced preview). E2 **down** reverses preview and mirrors seek range. E3 loads file unless E4 is held or load is guarded. FN+E3 requests delete. E4 navigates folder or goes up on file in subfolder, guarded by E3 hold. T3/C enters RECORD. T2 exits. |
| PSET | — | — | — | Voice preset 1–99 | E1 loads, E2 saves, E4 exits. T2 exits. |
| RECORD | Audio threshold | — | — | — | E1 **down** or T4 toggles threshold when idle, disarms it during capture. T4 while previewing stops playback and toggles threshold. T5/D toggles capture and can start over preview. E3 **down** starts/stops sample playback or stops capture. E4 exits to SMP and stops active capture/preview. |
| BPM | Fractional tenths | — | Clock source | Whole BPM | E3 cycles MASTER, SLV:CLCK, SLV:PPQN. E1 exits to DRAW. T3/C taps tempo with internal clock. T2 returns to remembered grid context. |
| NOTE_SHIFT | Pitch shift across pattern | Pitch shift on edit page | — | Time shift | E3 toggles transport, E4 returns to SINGLE, E2 can open mute overlay off row 16. |
| VELOCITY | Velocity | Probability | Condition / ratchet | Focused voice volume | Opening encoder release returns to grid. See [grid table](control-inventory.md#grid-presses-holds-and-releases). |

Sources: [mode and button dispatcher](../../platformio/toern.ino#L3065), [browser](../../platformio/toern_browser.ino), [sample controls](../../platformio/toern_sample.ino#L1190), [record state machine](../../platformio/toern.ino#L7503), [handbook PATTERN](../handbook/pattern.html), [KIT](../handbook/kit.html), [SAMPLE](../handbook/samples.html), [REC](../handbook/rec.html), and [BPM](../handbook/bpm.html).

## FILTER turns and presses

The four encoder turns adjust the four slots on the visible page. The slot table follows the active voice. Empty slots have no parameter. Parameter availability is also subject to the voice's DSP capabilities.

| Voices | Page index, 1-based | E1 | E2 | E3 | E4 |
| --- | --- | --- | --- | --- | --- |
| 1–8 | 1 | HCUT | LCUT | RVRB | BITC |
| 1–8 | 2 | RES | DTNE | OCTV | TIME |
| 1–8 | 3 | ATTC | DCAY | SUST | RLSE |
| 1–8 | 4 | DLAY | VOL | TRIG | — |
| 11 | 1 | HCUT | LCUT | RVRB | BITC |
| 11 | 2 | CUT | RES | FLT | DLAY |
| 11 | 3 | WAVE | INST | CENT | SEMI |
| 11 | 4 | ATTC | DCAY | SUST | RLSE |
| 11, 13, 14 | 5 | LFO R | LFO D | SPAN | ARP |
| 13, 14 | 1 | HCUT | LCUT | CENT | BITC |
| 13, 14 | 2 | CUT | RES | FLT | DLAY |
| 13, 14 | 3 | DTNE | OCTV | WAVE | — |
| 13, 14 | 4 | ATTC | DCAY | SUST | RLSE |

E1–E4 click selects or toggles the corresponding eligible slot as the voice's fast-filter target. E1 long or T3/C resets the current filter page. E4 long resets all pages on the voice. E3 long toggles play/pause with a 1 s start guard on pause. T2/B advances the page, T1/A requests exit. When opened from an app, the app may own the return path.

Sources: [common filter template](../../platformio/toern.ino#L1847), [voice templates](../../platformio/toern.ino#L12135), [filter UI](../../platformio/toern_filterUI.ino), and [handbook Sound](../handbook/sound.html).

## Menu knobs

E4 **turn** navigates the root list and each submenu. The root order is PATTERN, KIT, SAMPLE, BPM, VOLUME, PREFS, REC, MIDI, MODES, ETC, APPS. E4 **click** enters root items and invokes enabled submenu actions. E1 click generally goes straight back to DRAW/SINGLE, including from a submenu, except the bindings below. T1/T2 is the normal touch exit. Rows with no special click below inherit that navigation. For source branches retained off the normal menu arrays, use the actual menu array and ID together to decide whether they can be reached.

| Menu page | Turns besides E4 navigation | Extra click / hold behavior |
| --- | --- | --- |
| VOLUME → MAIN | E2 preview level, E3 main level | — |
| VOLUME → GAIN | E1 sample bus 1–4, E2 bus 5–8, E3 SYN or ALL | E3 toggles SYN / ALL assignment |
| VOLUME → LINE-OUT / DRIVE / PREVIEW | E3 line level / drive / preview trigger policy | — |
| VOLUME → SPEAKER | E3 speaker ON/OFF | E4 toggles |
| PREFS → VIEW / CONTROL / CURSOR / DRAW / MUTE / SUB-PATT / LEDS | E3 EASY/FULL, control layout, cursor appearance, paint handedness, INST/NEXT mute timing, bank enable, or brightness respectively | E3 click resets brightness on LEDS |
| PREFS → SWAP | E2 source voice, E3 destination voice, hold each while turning for its octave offset | E1 applies swap, E4 click does nothing |
| PREFS → ADVANCED | E4 selects subpage once entered | E4 click enters |
| ADVANCED → MATRIX | E3 panel geometry | E4 cycles geometry |
| ADVANCED → LGHT | E1 pulse length/off, E2 gap, E3 mix | E1 cycles lighting mode, E3 toggles mix, E4 click is suppressed on this value page. |
| ADVANCED → COLORS | E3 color scheme | E4 cycles scheme |
| ADVANCED → EYES | E3 screensaver delay/off | — |
| ADVANCED → MUTES | E1 selects channel 1–16 | E1 toggles mask membership |
| ADVANCED → 2-CH | E3 routing mode, in CH mode E1 voice and E2 output side | — |
| ADVANCED → USB-PREV / HF-CUT | E3 USB preview enable or high-frequency cut | E4 toggles USB-PREV |
| REC → INPUT / MIC / HP-FILT / LINE-IN | E3 input source / mic gain / HP filter / line-in level | E4 toggles HP-FILT |
| REC → TRIGGER / CLEAR | E3 fast capture trigger or clear policy | — |
| MIDI → CHANNEL / TRANSPORT / SEND / RECEIVE / FOLD / SIDE-CH / REPLACE | E3 MIDI voice selection, transport I/O, send type, note receive, fold, sidechain voice, or occupied-cell replacement respectively | — |
| MIDI → SYNC | E2 SNC1, E3 SNC2 timing | E2 long toggles transport with pause guard |
| MIDI → PPQN-IN | E1 input holdoff, E3 input rate/off | E3 toggles polarity |
| MIDI → PPQN-OUT | E1 pulse width, E2 STOP/CONT, E3 output rate/off | E3 toggles polarity |
| MODES → FLOW / LOOP / V-MODE / CHILD | E3 follow, loop length, voice loops, or simplified play respectively | E4 click is suppressed on the value pages. |
| MODES → P-MODE | E2 PAGE/GLOB, E3 playback/pattern behavior | E4 click is suppressed. |
| ETC → INFO | — | E4 starts logo loop. E4 again stops it. T3/C starts demo animation, which consumes a T1/A press and release to exit. |
| ETC → WEB / BATTERY | — | Display pages |
| ETC → CPU+MEM | E3 metric | E4 dispatch resets peak audio usage |
| ETC → SETS | E1 slot 1–99, E2 action | E3 applies selected action |
| ETC → RESET | E3 reset type | E2 applies. E4 click ignored. |

Sources: [menu page definitions](../../platformio/toern_menu.ino#L103), [menu turn handlers](../../platformio/toern_menu.ino#L3000), [menu switch actions](../../platformio/toern_menu.ino#L4527), [button routing and exceptions](../../platformio/toern.ino#L3271), and [handbook Menu map](../handbook/menus.html), [PREFS](../handbook/prefs.html), [MIDI](../handbook/midi.html), [MODES](../handbook/modes.html), and [ETC](../handbook/etc.html).

## Apps and auxiliary panels

APPS launcher E4 turns to select, clicks to launch, and holds to return to MENU. Outside an app's own controls, a background app can reserve a pad or leave the stock grid mapping in place. The normal v3.12 configuration defines LOOP, KITTY, AGENT, NOVATION and REMOTE. Other rows require a build that includes the app. Each row is sourced from its implementation and cross-checked against the [apps handbook](../handbook/apps.html) where documented.

| App / context | Turns | Buttons, touches, and mixed inputs |
| --- | --- | --- |
| [KITTY / TOUCHY](../../platformio/apps/touchy/toern_app_touchy.ino) | E1 pitch/octave, E2 velocity, E3 reverb, E4 lowcut, on last pad voice | T1–T5 trigger voices 1–5. E1–E4 click open SMP for voices 1–4. E1 hold records into last pad voice and release stops. E3 hold opens last pad FILTER, E4 hold returns to apps. |
| [LOOP](../../platformio/apps/looper/toern_app_looper.ino) performance | E1 next take length, E2 volume, E3 pitch, E4 select track. T5 held + E1 turn shifts a take in sixteenths. | T4 arms/controls recording. T4+T5 undo/redo. E1 hold clears selected track. E2 click opens voice FX, E3 toggles transport, E4 click toggles selected loop when T5 is up. T1 asks to exit/save, T2 enters DRAW and a new T2 press returns, T3 opens settings. Modular-only shortcuts E1 click arms the selected voice or cancels its pending/active take, E4 hold undoes. |
| LOOP settings and prompts | E1 stretch/tape, E2 count-in, E3 metronome, E4 bar/beat boundary. E4 selects prompt choice. | Click corresponding E1–E4 to toggle settings. T3 or T1 closes settings. E4 confirms load/save choices. T1 cancels load and starts fresh, T1/T2 cancels save prompt. During finish prompt T4 ends take, T5 drops take, T2 returns to capture. |
| [AGENT / AGEN](../../platformio/apps/agen/toern_app_agen.ino) | E1 scale, E2 density, E3 motion. In assignment view E1 selects voice and E2 assignment. | E3 click toggles assignment view, E4 enables/disables generation, E1 or T1 exits settings. In grid, plain FN tap switches generated playback / motif view. Core inputs apply with performance-view editing guards. |
| [NOVATION / LPAD app screen](../../platformio/apps/launchpad/toern_app_launchpad.ino) | — | E1 click toggles host integration. E4 click/hold returns to apps. Host controller mappings below. |
| [REMOTE](../../platformio/apps/remote/toern_app_remote.ino) | E2 selects MAIN or CONTROLLER before enabling. | E3 click enables/disables from settings. MAIN activates and returns to DRAW. E4 click/hold leaves settings. Active CONTROLLER sends all four encoders' turns and held buttons plus five pads to MAIN. Hold all four encoder buttons for 2 s on CONTROLLER to exit locally. Transported panel inputs merge into MAIN's normal controls. |
| [BACK / MP3-PLAY](../../platformio/apps/backing/toern_app_backing.ino) | E4 browses folders in picker | Player E1 previous/restart, E2 elapsed/remaining, E3 play/pause, E4 next. T1 exits app, T3 opens/cancels folder picker, T4 toggles auto-next, T5 toggles repeat. Picker E1 up, E4 descend, E3 choose current folder and start its first track. |
| [SONG](../../platformio/apps/song/toern_app_song.ino) | E2 pattern/page selection, E3 song step 1–64 | E1 click clears entry. E2 or E3 click assigns. E3 hold plays/stops song. E4 click/hold exits settings. |
| [AUTO](../../platformio/apps/auto/toern_app_auto.ino) | E1 output page count, E2/E3 source range | E1 click generates, E4 or T1 exits. |
| [PAINT / IMG](../../platformio/apps/img/toern_app_img.ino) | E3 enable/disable | E3 click toggles IMG, E4 click/hold or T1 leaves settings. In grid T1 cycles brush and E4 paints or cycles colors. With E4 held, move to stamp. |
| [PONG](../../platformio/apps/pong/toern_app_pong.ino) | E3 speed or off | E3 click toggles, E4 click/hold or T1 exits settings. Background ball retriggers in DRAW. |
| [DEMO-BTN](../../platformio/apps/4demo/toern_app_4demo.ino) | E3 enable | E3 click toggles. E4 click/hold exits. Enabled app claims T4 on eligible stock grid screens and triggers voice 13. |
| [SCRIBE](../../platformio/apps/scribe/app.cpp) | E4 setting, E3 value (SCR, TYPE, OVWR, CHRD, QNT, ROOT) | E3 cycles current setting, E4 or T1 exits to DRAW. Plain FN tap on eligible grid toggles arming. |
| [TUNE](../../platformio/apps/tune/app.cpp) | E1 guide voice, E2 octave, E3 correction rate, E4 amount | E1 or T3 toggles pitch view, E3 or T5 toggles sequencer transport, T1 exits to grid, T2 toggles input monitor, T4 toggles mic/line. |

### External controls and browser keys

| Input source | Stock mapping |
| --- | --- |
| Modular A–D | A/B/C/D are logical T1/T2/T3/T5. C+D requests fill. Source-specific handling in LOOPER is shown above. |
| NeoSliders | Each fitted/enabled slider controls sample hit level for its assigned hardware voice 1–4. Bottom is mute, top is full scale. Physical movement takes ownership from restored state. |
| Launchpad host, mixer | Each column addresses voice 1–8. Bottom pad row toggles mute, rows 2–6 set volume 0/4/8/12/16, row 7 toggles solo, row 8 selects voice. Arrows nudge cursor. |
| Launchpad host, global | User toggles transport. Keys toggles follow. Session switches mixer / pattern selector and leaves grid. Drums opens the note grid or toggles DRAW/SINGLE if already open. Stop/Solo/Mute toggles mute-all outside note grid. |
| Launchpad host, note grid | Pads toggle mapped note cells, right-column scene buttons mute voices, up/down moves voice, left/right moves page or bank view. |
| Launchpad host, pattern selector | Pads select A–H and page, arrows nudge selector. Hold Stop/Solo/Mute and press a pad to copy to that cell. Release it without using copy to toggle mute-all. |
| TŒRN REMOTE / MCP panel injection | Physical encoder indices and turns, four held button bits, five touch bits are delivered to the main input path. Releases and source disconnect reconcile held state with the local panel. |
| Ordinary MIDI / sync | Notes can trigger voices and write grid input depending on MIDI pages. Transport messages and analog clock are separate input origins. These have no encoder snapshot code. |
| Simulator encoder keys | `Q/W` → E1 +/− (up/down arrows also +/−), `R/T` → E2 −/+, `U/I` → E3 −/+, left/right arrows → E4 −/+ (left bracket or ü also E4+). Tab → E1 click/hold, Shift or Alt → E2, Space → E3, Enter → E4. |
| Simulator pads and shortcuts | `E P . X M` → T1–T5 down/up. Minus/ß aliases T1 and Equal/acute aliases T2. Numbers 1–8 select voices, or 1–5 play KITTY pads. F toggles FILTER, S toggles SINGLE, L toggles SMP for sample voices, D clears grid page, Escape exits applicable modes or cancels confirmation. State actions are browser implementations and can differ from device timing. |

Sources: [Launchpad dispatch](../../platformio/apps/launchpad/toern_launchpad.cpp#L454), [NeoSlider input](../../platformio/toern.ino#L4360), [REMOTE input](../../platformio/toern_control_input.ino), [MIDI](../../platformio/toern_midi.ino), [simulator keyboard](../../tools/sim/src/firmware/device.js#L2843), and [handbook Controls](../handbook/controls.html).

## Ambiguities to verify before replacing the stock map

- The handbook describes E1 erase as a press and E4 as a note toggle. The code dispatches L+R paint/erase on physical down, with separate long/release behavior. R and IMG bind E4 on short release.
- The handbook describes FN bank selection and encoder shorthand in operator terms. The code also receives simultaneous digits, and a single action can consume an event or switch modes before another chord completes. Test the order from idle for `0220` and `2002`.
- The PREFS handbook lists E3 click as another way to change CONTROL. The current E3 click dispatcher does not handle CONTROL. E3 turn does.
- Active menu labels come from the firmware arrays. Some older comments use zero-based encoder indices or former labels. Match navigation by menu context and actual handler guards.
- The handbook's overview names four default apps in some pages. The firmware app config at this baseline also enables LOOP. Treat fitted hardware and build flags as config dimensions.
- The same-poll left/right touch behavior and E3 as a stop control during SMP recording are good hardware test cases. The source calculates touch order from both edge tests and uses both record-specific polling and generic button routing.
