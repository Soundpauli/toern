# Stock control inventory for SD-card configuration

Baseline: TŒRN v3.12 source at `df88e69a`, including the stock panel, modular panel, and build-dependent app controls. This audit supersedes the [browser patch-bay proposal](control-patch-bay.md) as the starting point for remapping. The planned source of control assignments is an SD-card file. This inventory documents current behavior before firmware starts reading such a file.

Use the [menu, filter, app, and controller tables](control-inventory-screens.md) with the grid and touch tables below. The inventory treats the checked-in firmware as authoritative and uses the checked-in handbook for operator terminology and cross-checks. It reflects static source review.

## How to read the codes

- Physical encoders are **E1 E2 E3 E4**, left to right. Firmware array indices are zero-based. `0010` is E3 short **release**.
- A digit of `0` means no encoded event on that encoder. The physical button can still be down. `1` is a short release, `2` a reached long-hold threshold, and `9` a long release. The threshold is 200 ms. Short and long releases are transient snapshots. A hold can persist across polls. Raw down and held states are tracked independently.
- FN is the **T5** pad or external **D**. The stock button mapper derives a second namespace, with `4` short release, `3` hold, and `8` long release. It can remember FN from the press even if FN is released before the encoder. FN consumes unmapped core encoder turns and presses. Apps can claim buttons before this step.
- Local touch debounce is 10 ms down and 30 ms up. The external layout replaces capacitive input with A → T1, B → T2, C → T3, D → T5. There is no physical T4 on that layout. The fill has an explicit C+D binding.
- A chord here is a sampled state plus its guards, or an ordered sequence where specified. An encoder action may run before a second hold reaches its threshold. A config needs to preserve action timing and transition order explicitly.

Sources: [button state machine](../../platformio/toern.ino#L2268), [button snapshot dispatch](../../platformio/toern.ino#L6549), [FN mapper](../../platformio/toern_fn.ino), [panel aliases](../../platformio/toern_touch_input.ino), [touch timing](../../platformio/toern_touch_input.h), [handbook Controls](../handbook/controls.html).

## All 81 encoder snapshots

Bold indicates an exact stock matcher with an action somewhere, including exact app matchers. A dagger marks an exact stock branch whose body has no active action. The other cells have no exact actionable matcher in the current source. Individual-digit app rules, FN rules, raw button edges, and continuous turns can still act in those cells. In particular, a blank event field and an idle physical button are different inputs.

| E1 E2 ↓ / E3 E4 → | 00 | 01 | 02 | 10 | 11 | 12 | 20 | 21 | 22 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 00 | 0000 | **0001** | **0002** | **0010** | 0011 | 0012 | **0020** | 0021 | 0022† |
| 01 | **0100** | 0101 | 0102 | 0110 | 0111 | 0112 | 0120 | 0121 | 0122 |
| 02 | **0200** | **0201** | 0202 | 0210 | 0211 | 0212 | 0220 | 0221 | 0222 |
| 10 | **1000** | 1001 | 1002 | 1010 | 1011 | 1012 | 1020 | 1021 | 1022 |
| 11 | 1100† | 1101 | 1102 | 1110 | 1111 | 1112 | 1120 | 1121 | 1122 |
| 12 | 1200 | 1201 | 1202 | 1210 | 1211 | 1212 | 1220 | 1221 | 1222 |
| 20 | **2000** | 2001 | **2002** | 2010 | 2011 | 2012 | 2020 | 2021 | 2022 |
| 21 | 2100 | 2101 | 2102 | 2110 | 2111 | 2112 | 2120 | 2121 | 2122 |
| 22 | 2200 | 2201 | 2202 | 2210 | 2211 | 2212 | 2220 | 2221 | 2222 |

Other exact stock snapshots are `0009`, `0900`, `0909`, and `9000`. One frame can contain more than one release. The `0210` reference in a timeout comment is historical. The current random sample load while E2 is held is **E4**, `0201`. REMOTE CONTROLLER's four-encoder exit uses the physical hold mask and a 2 s timer, so it can act while a `2222` snapshot has no exact match. Existing app digit tests are listed separately to retain their precedence and wider match behavior.

## Grid presses, holds, and releases

| Context | Gesture | Current action and conditions |
| --- | --- | --- |
| DRAW / SINGLE, DRAW=L+R | E1 down | Erase cursor note on an editable row. Page row is excluded. |
| DRAW / SINGLE, DRAW=L+R | E4 down | Paint on an editable note row. Image paint has its own E4 branch. |
| DRAW / SINGLE | E1 short `1000` | Cancel an armed copy on release via the configured `cancel_copy` action. In L+R, press-down erases on note rows when no copy is armed. In R, and when no copy is armed, this click toggles Full Mute. |
| DRAW / SINGLE | E1 long `2000` | With a copy armed, release E1 to cancel it. Otherwise row 16 clears the edit page and copy state. DRAW clears all voices and SINGLE clears the focused voice. On other rows L+R erases and enables erase-on-move. In R it opens note details on a qualifying existing note with CHILD off. |
| DRAW / SINGLE | FN + E1 short | Toggle Full Mute on any row, in either DRAW style. The second press restores prior mutes. CHILD and recording block entry. |
| DRAW / SINGLE, DRAW=R | E1 short `1000` | Toggle Full Mute on any row, including the page row. A second E1 short restores prior mutes. An armed copy still cancels on this click and does not open the overlay. E1 long still opens note detail on a qualifying note, and does not toggle Full Mute. DRAW=L+R keeps E1 as erase and opens Full Mute only with FN + E1. |
| Full Mute | E2/E3/E4 short | E2 toggles the CH12 view, E3 the custom mask from PREFS → ADVANCED → MUTES, and E4 the all-voices view. These take precedence over normal short presses. The same group click returns to all muted. |
| Full Mute | Turns, other clicks, pads | The grid cursor is not drawn. Cursor, volume, page, and step turns are ignored, including encoder 2 channel volume and input gain, and the encoder counters are written back so the cursor does not jump on exit. A volume turn does not unmute the voice or show the volume bar. Paint, erase, voice-mute clicks, filter entry, page clear, copy/paste, and pad edits or mode changes are ignored. Playback continues. CHILD or leaving DRAW/SINGLE restores the saved mutes. |
| DRAW / SINGLE / NOTE_SHIFT | E3 short `0010` | Start from the beginning or pause (pause guard 200 ms). |
| DRAW row 1 | E2 short `0100` | Cycle input monitoring OFF/ON/ALL independently of turn bindings. The default comes from `cycle_input_monitoring`. CHILD and the Full Mute overlay retain their existing priority. |
| DRAW/SINGLE, other rows | E2 short `0100` | Toggle selected voice mute with CHILD off. SINGLE row 16 uses the configurable `open_note_shift` action. |
| DRAW / SINGLE / NOTE_SHIFT | E2 hold `0200` from idle | Enter momentary solo / mute overlay. Off the page row and CHILD off. E2 long release exits and restores mutes. |
| Mute overlay | E1 / E4 turn | E1 selects forward/reverse on sample rows. FN + E4 turn adjusts the fast filter. A plain E4 turn browses and auditions random samples. |
| Mute overlay | E4 short `0201` or `0001` | Load last random preview into selected sample voice. E1 long release resets direction display state/counter. |
| DRAW / SINGLE | E3 hold `0020` from idle | Open FILTER for an eligible voice with CHILD off. Sample voices 1–8 and synth voices 11/13/14. |
| DRAW / SINGLE, SD-configured | `set_note` / `delete_note` | Place or erase at the cursor. These are separate actions and exclude the page row. |
| DRAW / SINGLE, SD-configured | `record_live_note` | Audition and write at the quantized playback position. DRAW uses the voice’s base pitch and SINGLE uses the cursor pitch. |
| DRAW / SINGLE, page row | E4 short release `0001` | Copy or paste on row 16 in both DRAW styles. The JSON uses `copy_or_paste_page`, with separate `copy_page` and `paste_page` actions available. |
| DRAW / SINGLE, DRAW=R or IMG | E4 short release `0001` | On a note row, paint an empty cell, remove an existing cell in R, or cycle the brush/voice in IMG. |
| DRAW / SINGLE | E4 hold `0002` from idle | L+R over an existing note can open note detail. In grid, enable paint-on-move in L+R. In R, choose paint or erase from the starting cell. IMG drag stamps the selected color. |
| DRAW / SINGLE | E1+E4 holds `2002` | Clear the edit page and suppress immediate painting. |
| DRAW / SINGLE | E1 or E4 long release `9000` / `0009`, E2+E4 long release `0909` | Clear paint/erase hold flags. E2 long release `0900` also has grid cleanup. |
| VELOCITY | Release opening encoder | E4 long release exits L+R note detail. R-mode note detail exits on E1 physical release. |

The old `1100` copy/paste branch and `0022` load branches are empty. DRAW row 1 is the transport row and row 16 is the page row. Voice, edit page, CHILD, playback and AGEN read-only view restrictions apply to paint and erase. See [grid dispatcher](../../platformio/toern.ino#L3065), [down-edge and R-mode handling](../../platformio/toern.ino#L8366), [copy/paste implementation](../../platformio/toern.ino#L10917), [handbook Controls](../handbook/controls.html#chords), [Pages](../handbook/pages-more.html), and [Note detail](../handbook/note-detail.html).

## Grid turns and held turns

| Context | E1 turn | E2 turn | E3 turn | E4 turn |
| --- | --- | --- | --- | --- |
| DRAW / SINGLE, default | Row / pitch | Selected voice volume. DRAW row 1 uses the selected mic or line gain while monitoring is ON or ALL. | Edit page | Step / column, or fast filter with FN |
| Paint / erase held | Move vertically while editing eligible cells | Navigate page if assigned to page | Navigate page if assigned to page | Move horizontally while editing eligible cells |
| NOTE_SHIFT | Shift focused voice pitch across the pattern | Shift focused voice pitch on current edit page | No shift binding | Shift focused voice in time, wrapping across pattern span |
| VELOCITY | Note velocity | Probability 0/25/50/75/100% | Condition / ratchet | Focused voice volume |

DRAW E1 generally selects the voice via the row. SINGLE E1 selects pitch for the focused voice. EASY view can use a note's voice identity. P-MODE and V-MODE affect what a page or volume turn targets and how it is applied. Turning a control is a separate event even if its own encoder or another encoder is held. Paint and erase behavior follows cursor changes while the relevant flag is active.

Sources: [encoder polling and grid processing](../../platformio/toern.ino#L5625), [page and volume processing](../../platformio/toern.ino#L6174), [note shift](../../platformio/toern.ino#L8608), [handbook CONTROL](../handbook/prefs.html#ctrl).

## Settings that still change grid gestures

| Setting or state | Current behavior | Candidate for a common binding |
| --- | --- | --- |
| DRAW style | E4 sets on press-down in L+R. In R it toggles on short release and chooses paint or erase on hold. L+R uses E1 to erase. E1 also has a different idle ring. | Keep style-specific paint and erase. |
| DRAW style | Note details use E4 hold in L+R and E1 hold in R. | A common gesture could unify note details. Copy/paste already uses short E4 release on row 16 in both styles. |
| SUB-PATT | FN + E2 opens the selector in DRAW when enabled. While the selector is open, FN + E3 browses its pages. | The default FN + E1 fast filter leaves FN + E3 available for the selector. |
| IMG | E4 short cycles a painted cell’s color and E4 hold stamps a brush color. Note details are unavailable. T1 in IMG DRAW cycles the brush. | Keep brush actions tied to the image editor. |
| CHILD | Prevents filter, note details, mute/solo and Full Mute. Restricts the grid to page 1 and changes T2 to SINGLE toggle plus the menu-unlock sequence. | Keep the restrictions explicit and independent of DRAW style. |
| Recording / CLIC | The grid’s T3 can insert a live step, pause from row 1 while playing, or start a recording according to the recording setting. | Review separately with the recording controls. |
| VOICE, song, P-MODE | These settings decide whose page you edit, whether the grid page turn can change it, whether playback cues or follows, and whether level/mute reads from a page or globally. | Preserve the page and mix semantics when unifying gestures. |

## FN and mixed inputs

| Gesture | Context | Stock behavior |
| --- | --- | --- |
| FN + E4 turn in DRAW/SINGLE (E1 if fast filter is assigned to E4), FN + E1 turn elsewhere | Stock screens with a loaded sample on voice 1–8, outside capture and app ownership | Negative delta selects reverse, positive selects forward, with short direction feedback. Consume normal E1 turn. |
| FN + E2 turn, then FN release | DRAW with SUB-PATT on | Select bank A–H and apply or queue the switch on FN release. |
| FN + E3 turn | DRAW during FN bank selection | Preview page in selected bank. |
| FN + E2 long `0300` | DRAW or SINGLE | Generate companion material on current edit page in DRAW, or regenerate focused voice in SINGLE. |
| FN + E2 short `0400` | DRAW or SINGLE | Undo the last generation on that page if available. |
| FN + E2 short `0400` | PATTERN, numbered slot | Open delete confirmation. |
| FN + E2 short `0400` | KIT | Request kit deletion for a valid selection. |
| FN + E3 short `0040` | SMP | Request deletion of selected sample when eligible. |
| FN + T2/B | DRAW or SINGLE | Alternate arm/copy and paste for edit page/focused voice. This handler has no row-16 check. |
| FN tap and release | AGEN active on grid, or SCRIBE armed/available in its grid integration | Toggle performance/motif view or toggle SCRIBE arming. Using FN with an encoder or fill cancels the plain tap. |
| T4+T5 or C+D | Playing, outside touch-owning apps and capture | Queue F/F fill for selected voice. Can accumulate requests for different voices. Consumes the individual inputs until both release. |
| E2 held + E1/E3/E4 turn or E4 short | Mute overlay | See grid table. |
| E2 or E3 held + same encoder turn | PREFS → SWAP | E2 source octave shift or E3 destination octave shift. Release restores voice selection. |
| E3 physically held + E4 short, or E4 physically held + E3 short | SMP | Mutual exclusion guards block folder action or sample load respectively. |

Unmapped FN turns: E4 in the core, E2 outside bank selection, and E3 outside bank page preview. Unmapped FN button combinations have no action in the core mapper. Core FN actions that inspect an individual modified encoder can still trigger with other encoder digits present. The firmware evaluates PATTERN/SMP/KIT delete, grid generation, and undo checks in source order before consuming remaining FN events. App-owned combinations are listed in the [app table](control-inventory-screens.md#apps-and-auxiliary-panels).

Sources: [FN](../../platformio/toern_fn.ino), [FN press dispatch](../../platformio/toern.ino#L3065), [fill arbitration](../../platformio/toern.ino#L6622), [bank selector](../../platformio/toern_pattern_slots.ino#L299), [handbook Controls](../handbook/controls.html), [Generation](../handbook/generation.html), [Pattern](../handbook/pattern.html), [KIT](../handbook/kit.html), and [Samples](../handbook/samples.html).

## Touch and external buttons

| Input | Context | Stock action |
| --- | --- | --- |
| T1/A down | DRAW transport row | Start from beginning, including a retrigger while already playing. |
| T1/A down | DRAW voice row / SINGLE | Enter SINGLE on allowed voice or return to DRAW, after 140 ms chord grace. In IMG DRAW, cycle brush. |
| T1/A down | MENU or other stock screen | Leave menu to previous grid context, or request DRAW from other screens. App ownership and capture can intercept. |
| T2/B down | DRAW / SINGLE | Open MENU, or execute FN copy/paste. With CHILD on, act like SINGLE toggle and arm the menu unlock sequence. |
| T2/B then T1/A | CHILD, grid, within 2 s | Open MENU. The latch can survive release of T2. |
| T2/B down | FILTER | Next filter page, wrapping by voice. |
| T2/B down | MENU / BPM / PATTERN / KIT / SMP / PSET | Return to remembered grid context. File and BPM paths preserve the associated main menu selection. |
| T2/B down | PATTERN confirmation or NEW | Cancel confirmation. In NEW cancel creation and return to DRAW. |
| T1/A then T2/B | DRAW / SINGLE / MENU | Open SMP on voices 1–8 or PSET on 11/13/14. |
| T2/B then T1/A | DRAW / SINGLE / MENU | Open FILTER on a supported voice. When both new edges arrive in one poll, right-side tracking can win. Re-entry cooldown is 350 ms. |
| T3/C down | Playing DRAW/SINGLE, REC CLEAR=CLIC | Write trigger at live beat on eligible row, before other T3 grid actions. |
| T3/C down | Playing DRAW/SINGLE row 1 | Pause if CLIC did not take precedence. |
| T3/C down/held, release | Grid, recording TRIGGER=INST, eligible sample voice and row | Start fast capture on down and stop on release. |
| T3/C held, release | Grid, TRIGGER=SENS | Arm a 3 s countdown, cancel by early release, start on elapsed countdown and stop on release. |
| T3/C held | Grid, TRIGGER=ON1, playing | Hold at least 300 ms to queue count-in and timed capture. |
| REC contact on pin 2 | Grid, TRIGGER=−CON / +CON | −CON starts on contact grounded and stops on open. +CON starts on open and stops on grounded. Separate from panel C. |
| T3/C held | SMP | Enter RECORD via the debounced record input. |
| T3/C down | BPM, internal clock | Tap tempo with interval smoothing and timeout. |
| T3/C down | FILTER | Reset current filter page. |
| T3/C down | ETC → INFO | Start demo animation. |
| T4 down | DRAW / SINGLE | Audition only. DRAW uses the voice’s base pitch. SINGLE auditions the cursor pitch on note rows, including during playback. |
| T4 / T5(D) down | RECORD | Threshold and manual capture controls. See [RECORD screen](control-inventory-screens.md#file-transport-and-edit-screens). |
| T1/A held at startup | Boot | Release before 3 s to continue. At 3 s arms FULL reset. At 10 s held clears EEPROM. Keep as a separate boot input context. |

Sources: [touch dispatcher](../../platformio/toern.ino#L6660), [fast recording](../../platformio/toern.ino#L2877), [record state machine](../../platformio/toern.ino#L7503), [boot recovery](../../platformio/toern.ino#L5132), [handbook Controls](../handbook/controls.html), [Recording](../handbook/rec.html), and [Troubleshooting](../handbook/troubleshooting.html).

### Touch masks

The columns are held-state bits in order T1–T5. This accounts for all 32 masks without pretending each has a unique gesture. The chord rules look at edges, order, app and playback state. Additional held pads can still reach their own branches.

| Held-state family | Count | Stock interpretation |
| --- | --- | --- |
| `00...` | 8 | No T1/T2 gesture. T3, T4 and FN can apply. T4+T5 is the capacitive fill pair. C+D uses the T3/T5 bits on the external profile. |
| `10...` | 8 | T1 branch on rising edge plus eligible T3/T4/T5 actions. |
| `01...` | 8 | T2 branch on rising edge, with FN copy/paste when T5 is active on the grid, plus eligible T3/T4 actions. |
| `11...` | 8 | Ordered T1/T2 mode chord on a new both-held edge. Child-menu order has a separate T2→T1 sequence. T3/T4/T5 handlers and app ownership are evaluated independently of that chord. |

## What the SD config must represent

- All 81 button snapshots as stable four-character strings, including `0000`, with explicit unbound behavior. Support the release state `9` and preserve the difference between physical down, held, hold threshold, and release.
- An independent touch/button mask and ordering, encoder index and signed turn delta, previous state, timing thresholds, and input origin. This covers combined gestures without relying on copies of every rule for every held-mask permutation.
- Context keys for mode, menu and filter page, app/profile, panel layout, cursor band, voice and playback/recording state. Include active range, detents/step, direction and mode-entry value for turns where they currently depend on context.
- Ordered rules, explicit fallthrough and input consumption, ownership, held-state cleanup, and a distinct startup recovery path. Preserve the stock config as a reset baseline.
- Treat the inventory as the starting default. Verify on hardware the exact-same-poll cases, mixed holds that cross modes, and release handlers before claiming a round-trip replacement for the stock input path.
