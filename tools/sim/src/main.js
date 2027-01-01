import { kitRevision } from "./firmware/library.js";
import { STUDIO } from "./firmware/studio.js";
import { studioPack } from "./studioPack.js";
import { VERSION } from "./firmware/buildData.js";
import { TOUCHY_COLORS } from "./firmware/screens.js";
import { COL } from "./firmware/const.js";
import { createMatrix } from "./firmware/matrix.js";
import { createDevice } from "./firmware/device.js";
import { createLaunchpadController, isLaunchpadName } from "./launchpad.js";
import { createBitMidiBrowser } from "./bitMidiBrowser.js";
import { parseMidiFile, mapNotesToGrid, filterOverlappingNotes, buildMidiSubpatterns, suggestMidiSlots, MIDI_VOICE_LABELS, selectMidiPageWindow, MIDI_SUBPATTERN_STEPS, MIDI_SUBPATTERN_COUNT } from "./firmware/midiImport.js";
import { transferMidiSubpatterns } from "./firmware/midiSongTransfer.js";
import {
  parseSequencerOneZip,
  patternToImportCells,
  patternToFlatCells,
} from "./firmware/sequencerOneImport.js";
import { ToernSdSerial, joinSdPath } from "./firmware/sdSerial.js";
import { encodePatternRam, encodePatternFile, decodePatternRam, decodePatternFile } from "./firmware/patternFile.js";
import JSZip from "jszip";

const W = 480;
const H = 440;
const MATRIX = { x: 12, y: 8, w: 456, h: 232 };
const px = (x) => `${(x / W) * 100}%`;
const py = (y) => `${(y / H) * 100}%`;

const app = document.querySelector("#app");
const voiceButtons = [1, 2, 3, 4, 5, 6, 7, 8, 11, 13, 14].map((ch) => {
  const [r, g, b] = COL[ch];
  const y = ch + 1;
  const top = MATRIX.y + (16 - y + 0.5) * (MATRIX.h / 16);
  return `<button type="button" class="voice" data-ch="${ch}" aria-label="Voice ${ch}" aria-pressed="false" style="--c:rgb(${r},${g},${b});top:${py(top)}"><span class="voice-active" aria-hidden="true">--&gt;</span>${ch}<span class="voice-mute" aria-hidden="true"></span></button>`;
}).join("");

const ENCODERS = [75, 185, 295, 405];
const ENC_KEYS = [["Q / W", "TAB"], ["R / T", "⌥ / ⇧"], ["U / I", "SPACE"], ["← / → / Ü", "ENTER"]];
const encoders = ENCODERS.map((e, i) => `
  <div class="encoder" style="left:${px(e)};top:${py(352)}">
    <div class="ring">
      <div class="cap"></div>
      <span class="enc-keys"><span>${ENC_KEYS[i][0]}</span><span class="enc-break"></span><span>Press ${ENC_KEYS[i][1]}</span></span>
    </div>
  </div>`).join("");

const io = (side, kind, pos, label) => {
  const at = side === "front" ? `left:${px(pos)};top:100%` : `top:${py(pos)};${side === "l" ? "left:0" : "left:100%"}`;
  const yAttr = side === "front" ? "" : ` data-y="${pos}"`;
  return `<div class="io io--${side} io--${kind}" style="${at}"${yAttr} title="${label}"><span class="io-label">${label}</span></div>`;
};

app.innerHTML = `
  <div class="entry-gate" id="entry-gate" role="dialog" aria-modal="true" aria-labelledby="entry-title" hidden>
    <p class="gate-logo">TŒRN</p>
    <h1 class="entry-title" id="entry-title">Do you want to visit the mobile version now?</h1>
    <p class="entry-note">The mobile version is still in development, and not that informative, but still fun to use.</p>
    <div class="entry-actions">
      <button type="button" id="entry-yes">Yes</button>
      <button type="button" id="entry-no">No</button>
    </div>
  </div>
  <div class="rotate-gate" id="rotate-gate" role="dialog" aria-modal="true" aria-labelledby="rotate-title" hidden>
    <p class="gate-logo">TŒRN</p>
    <div class="rotate-icon" aria-hidden="true">
      <svg viewBox="0 0 64 64">
        <rect x="22" y="6" width="20" height="40" rx="3" fill="none" stroke="currentColor" stroke-width="2"/>
        <circle cx="32" cy="40" r="1.5" fill="currentColor"/>
        <path d="M46 16c6 4 9 10 9 16" fill="none" stroke="#c62828" stroke-width="2" stroke-linecap="round"/>
        <path d="M52 12l5 6-7 1.5z" fill="#c62828"/>
      </svg>
    </div>
    <p class="rotate-title" id="rotate-title">Rotate to landscape</p>
  </div>
  <div class="welcome-modal" id="welcome-modal" role="dialog" aria-modal="true" aria-labelledby="welcome-title" hidden>
    <div class="welcome-card">
      <p class="gate-logo welcome-logo">TŒRN</p>
      <p class="welcome-kicker">What's this?</p>
      <h2 class="welcome-title" id="welcome-title">TŒRN Simulator</h2>
      <p>Play the TŒRN groovebox in your browser. The simulator follows firmware ${VERSION}.</p>
      <p>The browser uses its own audio and timing. For the physical instrument, follow the <a href="https://handbook.toern.live/first-beat.html" target="_blank" rel="noopener">first beat guide</a>.</p>
      <div class="welcome-actions">
        <button type="button" class="welcome-dismiss" id="welcome-dismiss">Got it</button>
        <label class="welcome-remember">
          <input type="checkbox" id="welcome-hide"> Don't show again
        </label>
      </div>
    </div>
  </div>
  <div class="crosshair" aria-hidden="true"><span class="crosshair-x"></span><span class="crosshair-y"></span></div>
  <aside class="key-legend" aria-label="Keyboard shortcuts">
    <div class="key-brand">
      <p class="key-brand-logo">TŒRN<span>${VERSION}</span></p>
      <p class="key-brand-sub">Simulator</p>
    </div>
    <p class="status" id="status" role="status"></p>
    <p class="jump-help" id="jump-help"></p>
    <p class="status launchpad-status" id="launchpad-status" role="status">Launchpad: looking…</p>
    <hr>
    <h1 class="jump-title">Browser shortcuts</h1>
    <p>Press Space to play / pause. Click the grid first to activate browser audio. Turn the onscreen knobs with your mouse or use the keys below.</p>
    <ul class="key-legend-list">
      <li><kbd>1</kbd>–<kbd>8</kbd> voice</li>
      <li>Launchpad: cols = voices 1–8; row 1 mute, 2–6 volume, 7 solo, 8 select</li>
      <li><kbd>E</kbd> <kbd>P</kbd> <kbd>.</kbd> <kbd>X</kbd> <kbd>M</kbd> touch pads 1–5</li>
      <li><kbd>X</kbd> + <kbd>M</kbd> fill (while playing)</li>
      <li><kbd>S</kbd> single mode</li>
      <li><kbd>F</kbd> filter</li>
      <li><kbd>L</kbd> load sample</li>
      <li><kbd>D</kbd> clear page</li>
      <li><kbd>Esc</kbd> leave</li>
      <li class="key-legend-note">Focus the grid for device keys. Tab in the menu moves between controls.</li>
      <li><kbd>Q</kbd>/<kbd>↑</kbd>, <kbd>W</kbd>/<kbd>↓</kbd> [<kbd>Tab</kbd>] encoder 1</li>
      <li><kbd>R</kbd>, <kbd>T</kbd> [<kbd>⌥</kbd>/<kbd>⇧</kbd>] encoder 2</li>
      <li><kbd>U</kbd> + <kbd>⌥</kbd>/<kbd>⇧</kbd> hold, page row: full pattern</li>
      <li><kbd>U</kbd>, <kbd>I</kbd> [<kbd>Space</kbd>] encoder 3</li>
      <li><kbd>←</kbd>, <kbd>Ü</kbd>/<kbd>→</kbd> [<kbd>Enter</kbd>] encoder 4</li>
    </ul>
    <hr>
    <div class="jump-footer">
      <label class="jump-led">
        <span id="build-version-label">Panel layout · 32×16</span>
        <input type="checkbox" id="build-version" role="switch" aria-labelledby="build-version-label" checked>
      </label>
      <a class="jump-mobile-link" id="mobile-link" href="#mobile">Mobile / iPad</a>
    </div>
  </aside>
  <main class="device" id="device">
    <div class="chassis-wrap">
      <div class="rig">
      <aside class="quicknav">
        <div class="voices" role="group" aria-label="Voices">${voiceButtons}</div>
        <button type="button" class="quicknav-logo" aria-label="Toggle fullscreen">Œ</button>
      </aside>
      <div class="chassis">
        <p class="soon" hidden>coming soon</p>
        <div class="panel" style="height:${py(262)}" aria-hidden="true">
          <div class="joints joints--l"></div>
          <div class="joints joints--r"></div>
        </div>
        <div class="box" style="top:${py(248)}" aria-hidden="true">
          <div class="ledge"></div>
          <div class="joints joints--l"></div>
          <div class="joints joints--r"></div>
          <div class="joints joints--b"></div>
          <div class="engrave">TŒRN</div>
        </div>
        <div class="touch-shelf" aria-hidden="true"></div>
        <div class="midi-assign" id="midi-assign" hidden></div>
        <div class="matrix-bed" style="left:${px(MATRIX.x)};top:${py(MATRIX.y)};width:${px(MATRIX.w)};height:${py(MATRIX.h)}">
          <canvas id="matrix" tabindex="0" role="application" aria-label="TŒRN grid. Focus here for device keys. Arrow keys move, Enter paints, Space plays."></canvas>
        </div>
        <button type="button" class="pad" data-touch="1" style="left:${px(60)};top:${py(266)}" aria-label="Touch 1, key E, Single mode and Exit" title="Touch 1 (E)"><span>E</span><span class="io-label pad-hint pad-hint--r">Singlemode + Exit</span></button>
        <button type="button" class="pad" data-touch="2" style="left:${px(420)};top:${py(266)}" aria-label="Touch 2, key P, Menu" title="Touch 2 (P)"><span>P</span><span class="io-label pad-hint pad-hint--l">Menu</span></button>
        <button type="button" class="pad pad--aux" data-touch="4" style="left:${px(130)};top:${py(302.6)}" aria-label="Touch 4, key X, audition current voice"><span>X</span><span class="io-label pad-hint pad-hint--r">Audition</span></button>
        <button type="button" class="pad pad--aux" data-touch="5" style="left:${px(350)};top:${py(302.6)}" aria-label="Touch 5, key M, FN modifier"><span>M</span><span class="io-label pad-hint pad-hint--r">FN</span></button>
        ${encoders}
        <button type="button" class="pad pad--front" data-touch="3" style="left:${px(420)}" aria-label="Touch 3, key ., hold to record into voice" title="Touch 3 (., hold to record)"><span>.</span><span class="io-label">Hold to record</span></button>
        ${io("l", "jack", 310, "6.35mm stereo TRS line-out")}
        ${io("l", "usb", 362, "USB-C port")}
        ${io("l", "jack", 414, "6.35mm headphone-out")}
        ${io("r", "switch", 310, "On/off switch")}
        ${io("r", "mini", 362, "3.5mm MIDI-TRS-out")}
        ${io("r", "mini", 414, "3.5mm MIDI-TRS-in")}
        ${io("front", "mini", 60, "PPQN sync port")}
        ${io("front", "mic", 135, "Internal microphone")}
        ${io("front", "jack", 215, "6.35mm mic-input")}
        ${io("front", "jack", 295, "6.35mm stereo TRS line-in (left channel recorded)")}
        <nav class="mobile-shortcuts" hidden aria-label="Shortcuts">
          <button type="button" data-shortcut="single">Single</button>
          <button type="button" data-shortcut="wav">Sample</button>
          <button type="button" data-shortcut="filter">Filter</button>
          <button type="button" data-shortcut="clear">Clear</button>
          <button type="button" data-shortcut="menu">Menu</button>
        </nav>
      </div>
      </div>
    </div>
  </main>
  <aside class="jump" id="jump" aria-label="Simulator controls">
    <div id="jump-home">
      <section class="jump-group" aria-labelledby="patterns-heading">
        <h2 id="patterns-heading">Patterns + kits</h2>
        <button type="button" class="jump-primary" data-jump="empty"><span aria-hidden="true">+</span> New empty pattern</button>
        <button type="button" class="jump-action jump-disclosure" id="load-track" aria-expanded="false" aria-controls="load-track-sub">Load demo pattern</button>
        <div class="jump-sub" id="load-track-sub" hidden>
          ${STUDIO.map((demo,i) => `<button type="button" data-track="${i+1}">S${i+1} · ${htmlText(demo.genre)}</button>`).join("")}
        </div>
        <div class="kit-picker">
          <div class="kit-picker-label">
            <span id="kit-picker-label">Sample kit</span>
            <span id="kit-picker-status" role="status"></span>
          </div>
          <div class="kit-options" role="group" aria-labelledby="kit-picker-label">
            ${[0,1,2,3].map(kit => `<button type="button" data-kit="${kit}" aria-label="Kit ${kit}${kit===3?" · MIDI":""}" aria-pressed="false">${kit}${kit===3?" · MIDI":""}</button>`).join("")}
          </div>
          <div class="kit-options studio-kits" role="group" aria-label="Studio kits">
            ${STUDIO.map(({slot,name},i) => `<button type="button" data-kit="${slot}" title="S${i+1} · ${name} · KIT ${slot}" aria-label="S${i+1} ${name}" aria-pressed="false">S${i+1}</button>`).join("")}
          </div>
          <button type="button" id="studio-download">↓ S1–S5 for SD card</button>
        </div>
      </section>
      <section class="jump-group" aria-labelledby="modes-heading">
        <h2 id="modes-heading">Modes</h2>
        <div class="jump-modes">
          <button type="button" data-jump="draw">Draw</button>
          <button type="button" data-jump="single">Single mode</button>
          <button type="button" data-jump="filter">Sound controls</button>
          <button type="button" data-jump="wav">Sample browser</button>
          <button type="button" data-jump="bpm">BPM</button>
          <button type="button" data-jump="agen">Agent</button>
          <button type="button" data-jump="settings-menu">Device menu</button>
        </div>
        <label class="jump-field midi-output-field">USB MIDI output
          <select id="midi-output" disabled><option value="">No output</option></select>
        </label>
      </section>
      <section class="jump-group" aria-labelledby="transfer-heading">
        <h2 id="transfer-heading">Import &amp; transfer</h2>
        <button type="button" class="jump-action" id="import-midi">Import / find MIDI</button>
        <button type="button" class="jump-action" id="import-seq1">Import Sequencer One</button>
        <button type="button" class="jump-action" id="transfer-open">Transfer patterns</button>
        <div class="device-transfer" aria-label="Current pattern transfer">
          <p class="jump-panel-meta muted">Current pattern · notes and tempo</p>
          <button type="button" class="device-transfer-send" id="sd-push"><span aria-hidden="true">↑</span>Send to device</button>
          <button type="button" class="device-transfer-get" id="sd-pull-slot"><span aria-hidden="true">↓</span>Get from device</button>
        </div>
      </section>
      <section class="jump-group" id="assist-section" aria-labelledby="assist-heading">
        <h2 id="assist-heading" class="jump-led"><label for="assist-toggle">Assistive controls</label><input type="checkbox" id="assist-toggle" role="switch" aria-controls="assist-panel" aria-describedby="assist-toggle-hint"></h2>
        <p class="jump-panel-meta muted" id="assist-toggle-hint">Transport, screen reader updates and notes on this page.</p>
    <div class="assist" id="assist-panel" hidden>
      <p class="assist-live" id="assist-live" aria-live="polite" aria-atomic="true"></p>
      <p class="assist-cursor" id="assist-cursor">Cursor: —</p>
      <p class="assist-menu" id="assist-menu" hidden></p>
      <div class="assist-transport" role="group" aria-label="Transport">
        <button type="button" id="assist-play">Play / Stop</button>
        <button type="button" id="assist-paint">Paint cell</button>
        <button type="button" id="assist-erase">Erase cell</button>
        <button type="button" id="assist-clear">Clear page</button>
      </div>
      <div class="assist-voices" role="group" aria-label="Select voice">
        ${[1, 2, 3, 4, 5, 6, 7, 8].map((ch) => `<button type="button" data-assist-voice="${ch}">CH${ch}</button>`).join("")}
      </div>
      <h3 class="assist-heading">Notes on this page</h3>
      <ul class="assist-notes" id="assist-notes"></ul>
      <label class="jump-led"><span>LED simulation</span><input type="checkbox" id="led-style" checked></label>
      <label class="jump-led"><span>High contrast</span><input type="checkbox" id="a11y-contrast"></label>
    </div>
      </section>
    </div>
    <div class="jump-layer" id="import-layer" hidden>
      <div class="jump-layer-head">
        <button type="button" id="import-back">← Menu</button>
        <h2 class="jump-title">Import MIDI</h2>
      </div>
      <details class="bitmidi-browser" id="bitmidi-browser" open>
        <summary>Find a song · BitMidi</summary>
        <form class="bitmidi-search" role="search" aria-label="Search BitMidi">
          <input type="search" aria-label="Artist or song title" placeholder="Artist or song title" maxlength="160" required>
          <button type="submit">Search</button>
        </form>
        <label class="bitmidi-sort">Sort loaded results
          <select aria-label="Sort BitMidi results">
            <option value="relevance">Relevance</option>
            <option value="name">Name A–Z</option>
            <option value="plays">Most played</option>
          </select>
        </label>
        <p class="jump-panel-meta" role="status" aria-live="polite">Search the BitMidi catalog, then load an arrangement.</p>
        <ul class="bitmidi-results" aria-label="BitMidi search results"></ul>
        <button type="button" data-more hidden>More results</button>
        <p class="jump-panel-meta muted">Files provided by <a href="https://bitmidi.com/" target="_blank" rel="noopener noreferrer">BitMidi</a>.</p>
      </details>
      <label class="jump-drop" id="import-drop">
        <input type="file" id="import-file" accept=".mid,.midi,audio/midi" hidden>
        <span id="import-drop-label">Drop .mid or browse</span>
      </label>
      <div class="jump-layer-body" id="import-settings" hidden>
        <p class="jump-panel-meta" id="import-meta"></p>
        <label class="jump-field"><span id="import-start-label">Start page</span>
          <input type="range" id="import-start-page" min="1" max="1" step="1" value="1" aria-label="Song start page">
        </label>
        <label class="jump-field">Preview subpattern
          <select id="import-subpattern" aria-label="Preview subpattern"><option value="0">A</option></select>
        </label>
        <div class="jump-panel-row">
          <label>BPM
            <input type="number" id="import-bpm" min="30" max="300" step="0.0001">
            <span class="jump-readout" id="import-bpm-readout">120,0000</span>
          </label>
          <label>Grid
            <select id="import-sub">
              <option value="4">1/4</option>
              <option value="8">1/8</option>
              <option value="16" selected>1/16</option>
              <option value="32">1/32</option>
            </select>
          </label>
        </div>
        <details class="import-options">
          <summary>Import options</summary>
        <label class="jump-field">Time offset (seconds)
          <input type="range" id="import-offset" min="-8" max="8" step="0.01" value="0">
          <span class="jump-readout" id="import-offset-readout">0.00</span>
        </label>
        <label class="jump-panel-check">
          <input type="checkbox" id="import-transpose"> Transpose out-of-range notes
        </label>
        <label class="jump-panel-check">
          <input type="checkbox" id="import-overlap"> Filter overlapping notes on CH11
        </label>
        </details>
        <details class="import-mapping-help"><summary>How instruments are mapped</summary>
          <p class="jump-panel-meta">For a general-purpose MIDI sample kit, open KIT, select 3 with encoder 4 and press encoder 1 to load: kick, snare, hat, clap, tom, bass, electric piano and choir pad (CH1–8).</p>
          <p class="jump-panel-meta muted">Auto-map uses TŒRN roles: 1–5 drums, 11 instruments/lead, 13 keys, 14 bass, 8 vocals/pad; 6 bass and 7 keys are sample fallbacks. Drum tracks split by instrument; cymbals share the hat voice, other percussion shares tom. Unassigned parts need a manual choice. Uses the current kit and synth settings without retuning them. USB sends notes and tempo only; use the same kit and presets on the device.</p>
        </details>
        <p class="jump-panel-meta" id="import-mapping" role="status"></p>
        <ul class="jump-tracks" id="import-tracks"></ul>
        <button type="button" class="jump-panel-reset" id="import-reset">Reset to MIDI</button>
        <button type="button" class="jump-panel-reset" id="import-reset-sounds">Reset sound controls</button>
        <div class="device-transfer midi-transfer">
          <button type="button" class="device-transfer-send" id="import-send">SEND TO DEVICE &gt;</button>
        </div>
        <p class="jump-panel-meta" id="import-transfer-status" role="status"></p>
      </div>
      <p class="jump-panel-err" id="import-err" role="alert" hidden></p>
    </div>
    <div class="jump-layer" id="seq1-layer" hidden>
      <div class="jump-layer-head">
        <button type="button" id="seq1-back">← Menu</button>
        <h2 class="jump-title">Sequencer One</h2>
      </div>
      <label class="jump-drop" id="seq1-drop">
        <input type="file" id="seq1-file" accept=".zip,application/zip" hidden>
        <span id="seq1-drop-label">Drop Sequencer One .zip or browse</span>
      </label>
      <div class="jump-layer-body" id="seq1-settings" hidden>
        <p class="jump-panel-meta" id="seq1-meta"></p>
        <div class="jump-panel-row">
          <label>Voice
            <select id="seq1-ch">
              <option value="11" selected>CH11</option>
              <option value="13">CH13</option>
              <option value="14">CH14</option>
              <option value="1">CH1</option>
              <option value="2">CH2</option>
              <option value="3">CH3</option>
              <option value="4">CH4</option>
              <option value="5">CH5</option>
              <option value="6">CH6</option>
              <option value="7">CH7</option>
              <option value="8">CH8</option>
            </select>
          </label>
        </div>
        <p class="jump-panel-meta muted">Gate + pitch → pattern. Click a bank slot to show it; Save downloads TŒRN .txt files.</p>
        <ul class="jump-tracks seq1-list" id="seq1-list"></ul>
        <div class="sd-actions">
          <button type="button" id="seq1-save" disabled>Save selected</button>
          <button type="button" id="seq1-save-all" disabled>Save all</button>
        </div>
      </div>
      <p class="jump-panel-err" id="seq1-err" role="alert" hidden></p>
    </div>
    <div class="jump-layer" id="sd-layer" hidden>
      <div class="jump-layer-head">
        <button type="button" id="sd-back">← Menu</button>
        <h2 class="jump-title sd-title">Transfer patterns</h2>
      </div>
      <div class="sd-toolbar">
        <span class="jump-readout" id="sd-status" role="status">offline</span>
        <button type="button" class="jump-panel-reset" id="sd-disconnect" disabled>Disconnect</button>
      </div>
      <h3 class="jump-title">Pattern file</h3>
      <div id="sd-panel-file">
        <p class="jump-panel-meta muted">Browse and replace pattern files on the SD card. Simulator editing transfers notes and tempo; samples and complete sound recall require the device and matching kit.</p>
        <div class="sd-crumbs" id="sd-crumbs"></div>
        <div class="sd-list" id="sd-list" role="listbox" aria-label="SD card files"></div>
        <div class="sd-actions">
          <button type="button" class="jump-panel-reset" id="sd-pull" disabled>Replace sim with selected file</button>
        </div>
        <label class="jump-drop" id="sd-upload">
          <input type="file" id="sd-upload-file" multiple hidden>
          <span>Replace same name on real device</span>
        </label>
      </div>
      <p class="jump-panel-err" id="sd-err" role="alert" hidden></p>
    </div>
    <p class="jump-panel-meta" id="sd-xfer" role="status"></p>
  </aside>
  <div class="xfer-modal" id="xfer-modal" hidden>
    <div class="xfer-modal-card" role="dialog" aria-modal="true" aria-labelledby="xfer-modal-text">
      <p id="xfer-modal-text"></p>
      <div class="xfer-modal-actions">
        <button type="button" id="xfer-cancel">Cancel</button>
        <button type="button" id="xfer-ok">Replace</button>
      </div>
    </div>
  </div>
`;

const matrix = createMatrix(document.querySelector("#matrix"));
const device = createDevice(
  matrix,
  document.querySelector("#status"),
  [...document.querySelectorAll(".ring")]
);
const launchpadStatus = document.querySelector("#launchpad-status");
const launchpad = createLaunchpadController(device, {
  onStatus(text) {
    if (launchpadStatus) launchpadStatus.textContent = text;
  },
});
launchpad.start();
const midiOutput = document.querySelector("#midi-output");
device.onMidiPorts((ports, selected) => {
  const available = ports.filter(port => !isLaunchpadName(port.name));
  midiOutput.replaceChildren(new Option("No output",""), ...available.map(port => new Option(port.name || port.id,port.id)));
  midiOutput.value = available.some(port => port.id === selected) ? selected : "";
  midiOutput.disabled = available.length === 0;
});
midiOutput.addEventListener("change", () => device.selectMidiOutput(midiOutput.value));

const focusedPadKey = e => e.target?.matches?.(".pad") && (e.key === " " || e.key === "Enter");
window.addEventListener("keydown", (e) => { if (!focusedPadKey(e)) device.keydown(e); }, true);
window.addEventListener("keyup", (e) => { if (!focusedPadKey(e)) device.keyup(e); }, true);

const canvas = document.querySelector("#matrix");
const assistToggle = document.querySelector("#assist-toggle");
const assistPanel = document.querySelector("#assist-panel");
const assistLive = document.querySelector("#assist-live");
const assistCursor = document.querySelector("#assist-cursor");
const assistMenu = document.querySelector("#assist-menu");
const assistNotes = document.querySelector("#assist-notes");
let assistLastLive = "";
let assistNotesSig = "";
let assistEnabled = false;

function setAssistEnabled(on) {
  assistEnabled = !!on;
  assistToggle.checked = assistEnabled;
  assistToggle.setAttribute("aria-checked", assistEnabled ? "true" : "false");
  assistPanel.hidden = !assistEnabled;
  document.documentElement.classList.toggle("assist-on", assistEnabled);
  device.setAssistKeyGate(assistEnabled);
  localStorage.setItem("toern-web-assist", assistEnabled ? "1" : "0");
  if (assistEnabled) {
    assistLastLive = "";
    assistNotesSig = "";
    refreshAssistive(true);
    device.announceState();
  } else {
    assistLive.textContent = "";
    assistLastLive = "";
    setDeviceFocused(true);
  }
}

device.onAnnounce((text) => {
  if (!assistEnabled) return;
  if (text === assistLastLive) return;
  assistLastLive = text;
  assistLive.textContent = text;
  refreshAssistive(false);
});

function setDeviceFocused(on) {
  device.setDeviceFocus(on);
  canvas.classList.toggle("device-focused", on);
}

canvas.addEventListener("focus", () => setDeviceFocused(true));
canvas.addEventListener("blur", () => {
  // Keep device keys if focus moved to a voice/pad on the chassis.
  const ae = document.activeElement;
  if (ae?.closest?.(".device") && ae !== canvas) setDeviceFocused(true);
  else setDeviceFocused(false);
});
document.querySelector(".device")?.addEventListener("pointerdown", () => {
  if (document.activeElement !== canvas) canvas.focus({ preventScroll: true });
  setDeviceFocused(true);
});
document.querySelector(".jump")?.addEventListener("focusin", () => setDeviceFocused(false));
document.querySelector(".key-legend")?.addEventListener("focusin", () => setDeviceFocused(false));

function refreshAssistive(forceNotes = true) {
  if (!assistEnabled) return;
  const cur = device.cursor();
  const cell = device.cellAtCursor();
  const grid = device.gridMode();
  if (grid && cur.on) {
    const cellTxt = cell.empty ? "empty" : `voice ${cell.channel}, velocity ${cell.velocity}`;
    assistCursor.textContent = `Cursor: step ${cell.step}, row ${cell.row}, page ${cell.page} — ${cellTxt}`;
    assistMenu.hidden = true;
  } else {
    const menu = device.menuSummary();
    assistCursor.textContent = `Mode: ${menu.title}`;
    assistMenu.hidden = !menu.detail;
    assistMenu.textContent = menu.detail || "";
  }
  if (!forceNotes && !grid) return;
  const notes = device.pageNotes();
  const sig = `${device.page()}:${notes.map((n) => `${n.col}-${n.row}-${n.channel}-${n.velocity}`).join(",")}`;
  if (sig === assistNotesSig && !forceNotes) return;
  assistNotesSig = sig;
  if (!notes.length) {
    assistNotes.innerHTML = `<li class="assist-empty">No notes on this page.</li>`;
    return;
  }
  assistNotes.innerHTML = notes.map((n) => `
    <li>
      <button type="button" class="assist-note" data-col="${n.col}" data-row="${n.row}" aria-label="Step ${n.col}, row ${n.row}, voice ${n.channel}, velocity ${n.velocity}">
        Step ${n.col}, row ${n.row} — CH${n.channel} vel ${n.velocity}
      </button>
    </li>`).join("");
  assistNotes.querySelectorAll(".assist-note").forEach((btn) => {
    btn.addEventListener("click", () => {
      device.moveCursor(Number(btn.dataset.col), Number(btn.dataset.row));
      canvas.focus({ preventScroll: true });
      setDeviceFocused(true);
    });
  });
}

document.querySelector("#assist-play")?.addEventListener("click", () => device.togglePlay());
document.querySelector("#assist-paint")?.addEventListener("click", () => device.paintAtCursor());
document.querySelector("#assist-erase")?.addEventListener("click", () => device.eraseAtCursor());
document.querySelector("#assist-clear")?.addEventListener("click", () => device.clearPage());
document.querySelectorAll("[data-assist-voice]").forEach((btn) => {
  btn.addEventListener("click", () => device.selectVoice(Number(btn.dataset.assistVoice)));
});

assistToggle.addEventListener("change", () => setAssistEnabled(assistToggle.checked));

function urlWantsAssist() {
  const hash = (location.hash || "").replace(/^#/, "");
  if (!hash) return false;
  return hash.split(/[&/]/).some((part) => {
    const key = part.split("=")[0].trim().toLowerCase();
    if (key !== "assist") return false;
    const val = part.includes("=") ? part.slice(part.indexOf("=") + 1).toLowerCase() : "1";
    return val !== "0" && val !== "false" && val !== "off";
  });
}

function syncAssistFromUrl() {
  if (urlWantsAssist()) setAssistEnabled(true);
}

setAssistEnabled(urlWantsAssist() || localStorage.getItem("toern-web-assist") === "1");
window.addEventListener("hashchange", syncAssistFromUrl);

let mobileUi = false;

function urlWantsMobile() {
  const hash = (location.hash || "").replace(/^#/, "");
  if (!hash) return false;
  return hash.split(/[&/]/).some((part) => {
    const key = part.split("=")[0].trim().toLowerCase();
    if (key !== "mobile") return false;
    const val = part.includes("=") ? part.slice(part.indexOf("=") + 1).toLowerCase() : "1";
    return val !== "0" && val !== "false" && val !== "off";
  });
}

async function setMobileUi(on) {
  mobileUi = !!on;
  document.documentElement.classList.toggle("mobile-ui", mobileUi);
  const assistHost = document.querySelector(mobileUi ? ".key-legend" : "#jump-home");
  assistHost.append(document.querySelector("#assist-section"));
  try {
    if (mobileUi) {
      const root = document.documentElement;
      if (!document.fullscreenElement && root.requestFullscreen) await root.requestFullscreen();
      else if (!document.fullscreenElement && root.webkitRequestFullscreen) root.webkitRequestFullscreen();
    } else if (document.fullscreenElement) {
      await document.exitFullscreen?.();
    } else if (document.webkitFullscreenElement) {
      document.webkitExitFullscreen?.();
    }
  } catch { /* iOS / blocked */ }
}

document.querySelector("#mobile-link")?.addEventListener("click", () => {
  const root = document.documentElement;
  if (!document.fullscreenElement && root.requestFullscreen) root.requestFullscreen().catch(() => {});
  else if (!document.fullscreenElement && root.webkitRequestFullscreen) root.webkitRequestFullscreen();
});
document.querySelector(".quicknav-logo")?.addEventListener("click", () => {
  const root = document.documentElement;
  const active = document.fullscreenElement || document.webkitFullscreenElement;
  if (active) {
    (document.exitFullscreen || document.webkitExitFullscreen)?.call(document);
    return;
  }
  if (root.requestFullscreen) root.requestFullscreen().catch(() => {});
  else if (root.webkitRequestFullscreen) root.webkitRequestFullscreen();
});

function syncMobileFromUrl() {
  setMobileUi(urlWantsMobile()).then(() => markVoice());
}

localStorage.removeItem("toern-web-mobile");
syncMobileFromUrl();
window.addEventListener("hashchange", syncMobileFromUrl);

const a11yContrast = document.querySelector("#a11y-contrast");
if (a11yContrast) {
  a11yContrast.checked = localStorage.getItem("toern-web-a11y-contrast") === "1";
  document.documentElement.classList.toggle("a11y-contrast", a11yContrast.checked);
  a11yContrast.addEventListener("change", () => {
    localStorage.setItem("toern-web-a11y-contrast", a11yContrast.checked ? "1" : "0");
    document.documentElement.classList.toggle("a11y-contrast", a11yContrast.checked);
  });
}

let drag = null;

function cellFromEvent(e) {
  const rect = canvas.getBoundingClientRect();
  const cols = device.cols();
  const col = Math.min(cols, Math.floor(((e.clientX - rect.left) / rect.width) * cols) + 1);
  const fromTop = Math.min(15, Math.floor(((e.clientY - rect.top) / rect.height) * 16));
  const row = 16 - fromTop;
  return { col, row };
}

canvas.addEventListener("contextmenu", (e) => e.preventDefault());
let press = null;
function endPress(unpaint) {
  if (!press) return;
  clearTimeout(press.timer);
  if (unpaint && press.had && !press.moved && !press.long) device.pointer(press.col, press.row, true, false);
  press = null;
}
canvas.addEventListener("pointerdown", (e) => {
  if (e.button === 2) {
    drag = true;
    canvas.setPointerCapture(e.pointerId);
    const { col, row } = cellFromEvent(e);
    device.pointer(col, row, true, false);
    return;
  }
  if (e.button !== 0) return;
  const { col, row } = cellFromEvent(e);
  const had = device.cellTaken(col, row) && !device.canReplaceAt(col, row);
  press = { col, row, had, moved: false, long: false, timer: 0 };
  drag = false;
  canvas.setPointerCapture(e.pointerId);
  if (!had) device.pointer(col, row, false, true);
  else press.timer = setTimeout(() => {
    if (!press || press.moved) return;
    press.long = true;
    device.hover(press.col, press.row);
    device.velocity();
  }, 500);
});
canvas.addEventListener("pointermove", (e) => {
  if (drag === null) return;
  if (e.buttons === 0) return;
  const { col, row } = cellFromEvent(e);
  if (press && (col !== press.col || row !== press.row)) {
    press.moved = true;
    clearTimeout(press.timer);
  }
  device.pointer(col, row, drag === true, false);
});
canvas.addEventListener("pointerup", () => { endPress(true); drag = null; });
canvas.addEventListener("pointercancel", () => { endPress(false); drag = null; });

document.querySelectorAll(".pad").forEach((pad) => {
  const id = Number(pad.dataset.touch);
  const pressPad = () => {
    pad.classList.add("on");
    device.touch(id, true);
  };
  const releasePad = () => {
    pad.classList.remove("on");
    device.touch(id, false);
  };
  pad.addEventListener("pointerdown", (e) => {
    if (e.button !== 0) return;
    pad.setPointerCapture(e.pointerId);
    pressPad();
  });
  pad.addEventListener("pointerup", releasePad);
  pad.addEventListener("pointercancel", releasePad);
  pad.addEventListener("lostpointercapture", releasePad);
  // Keyboard / SR activate via click
  pad.addEventListener("keydown", (e) => {
    if (e.key === " " || e.key === "Enter") {
      e.preventDefault();
      if (!e.repeat) pressPad();
    }
  });
  pad.addEventListener("keyup", (e) => {
    if (e.key === " " || e.key === "Enter") {
      e.preventDefault();
      releasePad();
    }
  });
});
document.querySelectorAll(".voice").forEach((btn) => {
  btn.addEventListener("click", (e) => {
    if (btn.dataset.skipClick === "1") {
      btn.dataset.skipClick = "";
      e.preventDefault();
      return;
    }
    device.selectVoice(Number(btn.dataset.ch));
  });
});

const VOICE_LONG_MS = 420;
let voiceGesture = null;
function voiceUnder(x, y) {
  const nav = document.querySelector(".quicknav");
  const buttons = [...document.querySelectorAll(".voice")];
  if (!nav || !buttons.length) return null;
  const box = nav.getBoundingClientRect();
  if (x < box.left - 12 || x > box.right + 12 || y < box.top - 12 || y > box.bottom + 12) return null;
  let best = null;
  let bestD = Infinity;
  for (const b of buttons) {
    const r = b.getBoundingClientRect();
    const d = Math.abs(y - (r.top + r.height / 2));
    if (d < bestD) { bestD = d; best = b; }
  }
  return best;
}
const quicknav = document.querySelector(".quicknav");
function blockMobileChrome(e) {
  if (!document.documentElement.classList.contains("mobile-ui")) return;
  e.preventDefault();
}
["contextmenu", "dragstart", "selectstart", "gesturestart"].forEach((type) => {
  document.addEventListener(type, blockMobileChrome, { capture: true });
});
quicknav?.addEventListener("selectstart", (e) => e.preventDefault());
quicknav?.addEventListener("contextmenu", (e) => e.preventDefault());
document.querySelector(".voices")?.addEventListener("pointerdown", (e) => {
  const btn = e.target.closest?.(".voice");
  if (!btn || e.button !== 0) return;
  e.preventDefault();
  e.currentTarget.setPointerCapture?.(e.pointerId);
  const ch = Number(btn.dataset.ch);
  const onMute = !!e.target.closest?.(".voice-mute");
  const g = {
    id: e.pointerId,
    origin: btn,
    startCh: ch,
    ch,
    x: e.clientX,
    y: e.clientY,
    onMute,
    drag: false,
    solo: false,
    latched: false,
    timer: setTimeout(() => {
      if (!voiceGesture || voiceGesture.drag) return;
      voiceGesture.long = true;
      voiceGesture.latched = true;
      btn.dataset.skipClick = "1";
      if (voiceGesture.onMute) device.soloHold(ch);
      else device.toggleMute(ch);
    }, VOICE_LONG_MS),
  };
  voiceGesture = g;
});
document.querySelector(".voices")?.addEventListener("pointermove", (e) => {
  const g = voiceGesture;
  if (!g || e.pointerId !== g.id) return;
  if (!g.drag && Math.hypot(e.clientX - g.x, e.clientY - g.y) > 8) {
    g.drag = true;
    g.solo = true;
    clearTimeout(g.timer);
    g.origin.dataset.skipClick = "1";
    device.soloHold(g.startCh);
  }
  if (!g.drag || g.long) return;
  const hit = voiceUnder(e.clientX, e.clientY);
  if (!hit) return;
  const ch = Number(hit.dataset.ch);
  if (ch !== g.ch) {
    g.ch = ch;
    device.soloHold(ch);
  }
});
function endVoiceGesture(e) {
  const g = voiceGesture;
  if (!g || e.pointerId !== g.id) return;
  clearTimeout(g.timer);
  voiceGesture = null;
  if (g.origin) g.origin.dataset.skipClick = "1";
  if (g.latched) return;
  if (g.solo) device.soloRelease();
  else if (!g.long && !g.drag && g.onMute) device.unmute(g.startCh);
  else if (!g.long && !g.drag) device.selectVoice(g.startCh);
}
document.querySelector(".voices")?.addEventListener("pointerup", endVoiceGesture);
document.querySelector(".voices")?.addEventListener("pointercancel", endVoiceGesture);
const buildVersion = document.querySelector("#build-version");
const buildVersionLabel = document.querySelector("#build-version-label");
function syncBuildVersion(wide) {
  const isV2 = !!wide;
  buildVersion.checked = isV2;
  buildVersion.setAttribute("aria-checked", isV2 ? "true" : "false");
  buildVersionLabel.textContent = `Panel layout · ${isV2 ? "32×16" : "16×16"}`;
}
buildVersion.addEventListener("change", () => {
  device.setDevice(buildVersion.checked ? 2 : 1);
});
const LED_PRESET = {
  1: { boost: 0, size: 29, diffuse: 11, blur: 49, base: 0, capOn: 46, capOff: 15, capOpacity: 100 },
  2: { boost: 109, size: 45, diffuse: 23, blur: 59, base: 0, capOn: 61, capOff: 26, capOpacity: 100 },
};
function applyLedPreset(gen) {
  matrix.setLook(LED_PRESET[gen === 1 ? 1 : 2]);
}
const ledStyle = document.querySelector("#led-style");
ledStyle.checked = localStorage.getItem("toern-web-led") !== "0";
if (ledStyle.checked) matrix.setPhoto(true);
ledStyle.addEventListener("change", () => {
  localStorage.setItem("toern-web-led", ledStyle.checked ? "1" : "0");
  matrix.setPhoto(ledStyle.checked);
});
document.querySelectorAll(".encoder").forEach((encoder, i) => {
  let gesture = null;
  // Linear drag like common web knobs: vertical (and horizontal) distance in
  // pixels, not angular travel around the ring centre.
  const DETENT_PX = 14;
  encoder.addEventListener("pointerdown", (e) => {
    if (e.button !== 0) return;
    encoder.classList.add("pressed");
    device.knobDown(i);
    gesture = {
      x: e.clientX,
      y: e.clientY,
      lastX: e.clientX,
      lastY: e.clientY,
      acc: 0,
      turned: false,
    };
    encoder.setPointerCapture(e.pointerId);
  });
  encoder.addEventListener("pointermove", (e) => {
    if (!gesture) return;
    const moved = Math.hypot(e.clientX - gesture.x, e.clientY - gesture.y);
    if (moved < 6) return;
    const dx = e.clientX - gesture.lastX;
    const dy = e.clientY - gesture.lastY;
    gesture.lastX = e.clientX;
    gesture.lastY = e.clientY;
    // Down / right → same direction as wheel-down; up / left → opposite.
    gesture.acc += dy + dx;
    const sense = i === 0 && device.gridMode() ? -1 : 1;
    while (gesture.acc >= DETENT_PX) {
      device.rotate(i, sense);
      gesture.acc -= DETENT_PX;
      gesture.turned = true;
    }
    while (gesture.acc <= -DETENT_PX) {
      device.rotate(i, -sense);
      gesture.acc += DETENT_PX;
      gesture.turned = true;
    }
  });
  const release = () => {
    encoder.classList.remove("pressed");
    device.knobUp(i, !!(gesture && gesture.turned));
    gesture = null;
  };
  encoder.addEventListener("pointerup", release);
  encoder.addEventListener("pointercancel", () => {
    encoder.classList.remove("pressed");
    if (gesture) device.knobUp(i, !!gesture.turned);
    gesture = null;
  });
  let wheelAcc = 0;
  encoder.addEventListener("wheel", (e) => {
    e.preventDefault();
    let dy = e.deltaY;
    if (e.deltaMode === 1) dy *= 40;
    else if (e.deltaMode === 2) dy *= 800;
    wheelAcc += dy;
    const sense = i === 0 && device.gridMode() ? -1 : 1;
    const notch = 50;
    while (wheelAcc >= notch) {
      device.rotate(i, sense);
      wheelAcc -= notch;
    }
    while (wheelAcc <= -notch) {
      device.rotate(i, -sense);
      wheelAcc += notch;
    }
  }, { passive: false });
});

const encodersEl = [...document.querySelectorAll(".encoder")];
function pressKey(e) {
  if (e.repeat) return;
  if (e.code === "Tab" || e.key === "Tab") return 0;
  if (e.key === "Alt" || e.code === "AltLeft" || e.code === "AltRight"
    || e.key === "Shift" || e.code === "ShiftLeft" || e.code === "ShiftRight") return 1;
  if (e.key === " ") return 2;
  if (e.key === "Enter") return 3;
  return -1;
}
const TOUCH_PAD_CODES = { KeyE: 1, KeyP: 2, Period: 3, KeyX: 4, KeyM: 5 };
function touchKey(e) {
  if (!e.metaKey && !e.ctrlKey && !e.altKey && TOUCH_PAD_CODES[e.code]) return TOUCH_PAD_CODES[e.code];
  if (e.key === "ß" || e.key === "ẞ" || e.key === "-" || e.code === "Minus") return 1;
  if (e.key === "´" || e.code === "Equal") return 2;
  return 0;
}
window.addEventListener("keydown", (e) => {
  const i = pressKey(e);
  if (i >= 0) encodersEl[i].classList.add("pressed");
  const touch = touchKey(e);
  if (touch && !e.repeat) document.querySelector(`.pad[data-touch="${touch}"]`)?.classList.add("on");
}, true);
window.addEventListener("keyup", (e) => {
  const i = pressKey(e);
  if (i >= 0) encodersEl[i].classList.remove("pressed");
  const touch = touchKey(e);
  if (touch) document.querySelector(`.pad[data-touch="${touch}"]`)?.classList.remove("on");
}, true);

document.querySelectorAll(".jump button[data-jump]").forEach((btn) => {
  btn.addEventListener("click", () => device.jump(btn.dataset.jump));
});
document.querySelectorAll(".mobile-shortcuts [data-shortcut]").forEach((btn) => {
  btn.addEventListener("click", () => {
    const name = btn.dataset.shortcut;
    if (name === "clear") device.clearPage();
    else if (name === "single" && device.mode() === "single") device.jump("draw");
    else device.jump(name);
  });
});
const loadTrack = document.querySelector("#load-track");
const kitButtons = [...document.querySelectorAll("[data-kit]")];
const kitStatus = document.querySelector("#kit-picker-status");
let kitRequest = 0;
async function chooseKit(slot, demo) {
  const request = ++kitRequest;
  kitStatus.textContent = "Loading…";
  try {
    await device.selectKit(slot, demo);
    if (request === kitRequest) kitStatus.textContent = "";
  } catch {
    if (request === kitRequest) kitStatus.textContent = "Could not load kit";
  }
}
kitButtons.forEach(button => button.addEventListener("click", () => chooseKit(Number(button.dataset.kit))));
const studioDownload = document.querySelector("#studio-download");
studioDownload.addEventListener("click", async () => {
  studioDownload.disabled = true;
  studioDownload.textContent = "Preparing SD card ZIP…";
  try {
    const bytes = await studioPack(async path => {
      const res = await fetch("/sd/" + path + kitRevision(Number(path.split("/")[1])));
      if (!res.ok) throw new Error(path);
      return res.arrayBuffer();
    });
    downloadBlob("TOERN-S1-S5.zip", new Blob([bytes], {type:"application/zip"}));
    studioDownload.textContent = "↓ S1–S5 for SD card";
  } catch {
    studioDownload.textContent = "Download failed · retry";
  } finally {
    studioDownload.disabled = false;
  }
});
const loadTrackSub = document.querySelector("#load-track-sub");
const jumpHome = document.querySelector("#jump-home");
const importMidiBtn = document.querySelector("#import-midi");
const importLayer = document.querySelector("#import-layer");
const importBack = document.querySelector("#import-back");
const importDrop = document.querySelector("#import-drop");
const importFile = document.querySelector("#import-file");
const importDropLabel = document.querySelector("#import-drop-label");
const importSettings = document.querySelector("#import-settings");
const importMeta = document.querySelector("#import-meta");
const importStartPage = document.querySelector("#import-start-page");
const importSubpattern = document.querySelector("#import-subpattern");
const importTransferStatus = document.querySelector("#import-transfer-status");
const importSend = document.querySelector("#import-send");
let importPageCols = 0;
const importStartLabel = document.querySelector("#import-start-label");
const importBpm = document.querySelector("#import-bpm");
const importBpmReadout = document.querySelector("#import-bpm-readout");
const importSub = document.querySelector("#import-sub");
const importOffset = document.querySelector("#import-offset");
const importOffsetReadout = document.querySelector("#import-offset-readout");
const importTranspose = document.querySelector("#import-transpose");
const importMapping = document.querySelector("#import-mapping");
const importOverlap = document.querySelector("#import-overlap");
const importTracks = document.querySelector("#import-tracks");
const importReset = document.querySelector("#import-reset");
const importErr = document.querySelector("#import-err");
const midiAssign = document.querySelector("#midi-assign");

let midiDraft = null;
let importTimer = 0;
let importDragTrack = null;
let midiLoadId = 0;
const bitMidiBrowser = createBitMidiBrowser(document.querySelector("#bitmidi-browser"),
  (file, signal) => loadMidiFile(file, signal), () => { midiLoadId++; });

const MIDI_ASSIGN_CHS = [1, 2, 3, 4, 5, 6, 7, 8, 11, 13, 14];

const defaultSlots = suggestMidiSlots;
function midiVoiceLabel(ch) { return `CH${ch} · ${MIDI_VOICE_LABELS[ch]}`; }
function htmlText(value) {
  return String(value).replace(/[&<>"']/g, c => ({"&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#39;"}[c]));
}

function trackToChannelMap() {
  const map = new Map();
  if (!midiDraft) return map;
  for (const ch of MIDI_ASSIGN_CHS) {
    const id = midiDraft.slots[ch];
    if (id != null) map.set(id, ch);
  }
  return map;
}

function assignTrackToChannel(trackId, channel) {
  if (!midiDraft || !MIDI_ASSIGN_CHS.includes(channel)) return;
  let fromCh = null;
  for (const ch of MIDI_ASSIGN_CHS) {
    if (midiDraft.slots[ch] === trackId) { fromCh = ch; break; }
  }
  const displaced = midiDraft.slots[channel];
  midiDraft.slots[channel] = trackId;
  if (fromCh != null && fromCh !== channel) midiDraft.slots[fromCh] = displaced;
}

function clearChannel(channel) {
  if (!midiDraft || !MIDI_ASSIGN_CHS.includes(channel)) return;
  midiDraft.slots[channel] = null;
}

function closeImport() {
  bitMidiBrowser.cancelLoad();
  midiLoadId++;
  importLayer.hidden = true;
  importMidiBtn.classList.remove("on");
  midiAssign.hidden = true;
  midiAssign.classList.remove("on");
  if (seq1Layer?.hidden && sdLayer?.hidden) jumpHome.hidden = false;
}

function openImport() {
  closeLoadTrack();
  closeSdPanel();
  closeSeq1();
  jumpHome.hidden = true;
  importLayer.hidden = false;
  importMidiBtn.classList.add("on");
  if (midiDraft) {
    midiAssign.hidden = false;
    midiAssign.classList.add("on");
    renderMidiAssign();
  }
  document.querySelector("#import-back")?.focus();
}

function closeLoadTrack() {
  loadTrackSub.hidden = true;
  loadTrack.setAttribute("aria-expanded", "false");
  loadTrack.classList.remove("on");
}

function setImportErr(msg) {
  importErr.hidden = !msg;
  importErr.textContent = msg || "";
}

function formatBpm(v) {
  return Number(v).toFixed(4).replace(".", ",");
}

function syncBpmReadout() {
  importBpmReadout.textContent = formatBpm(Number(importBpm.value) || 0);
}

function syncOffsetReadout() {
  const v = Number(importOffset.value) || 0;
  importOffsetReadout.textContent = `${v >= 0 ? "+" : ""}${v.toFixed(2)}s`;
}

function midiSlotTop(ch, matrixBox, chassisH) {
  const y = ch + 1;
  const top = matrixBox.y + (16 - y + 0.5) * (matrixBox.h / 16);
  return `${(top / chassisH) * 100}%`;
}

function renderMidiAssign() {
  if (!midiDraft) {
    midiAssign.hidden = true;
    midiAssign.classList.remove("on");
    return;
  }
  midiAssign.hidden = false;
  midiAssign.classList.add("on");
  const byId = new Map(midiDraft.tracks.map((t) => [t.id, t]));
  midiAssign.innerHTML = MIDI_ASSIGN_CHS.map((ch) => {
    const [r, g, b] = COL[ch];
    const tid = midiDraft.slots[ch];
    const track = tid != null ? byId.get(tid) : null;
    const label = track ? htmlText(track.name) : htmlText(midiVoiceLabel(ch));
    const filled = track ? "filled" : "empty";
    return `<button type="button" class="midi-slot ${filled}" data-ch="${ch}" style="--c:rgb(${r},${g},${b})" aria-label="${track ? `${htmlText(track.name)} on ${htmlText(midiVoiceLabel(ch))}. Click to clear.` : `${htmlText(midiVoiceLabel(ch))}, drop or assign a track`}">
      <span class="midi-slot-ch" aria-hidden="true">${ch}</span>
      <span class="midi-slot-name">${label}</span>
    </button>`;
  }).join("");

  midiAssign.querySelectorAll(".midi-slot").forEach((slot) => {
    const ch = Number(slot.dataset.ch);
    slot.addEventListener("dragover", (e) => {
      e.preventDefault();
      e.dataTransfer.dropEffect = "copy";
      slot.classList.add("drag-over");
    });
    slot.addEventListener("dragleave", () => slot.classList.remove("drag-over"));
    slot.addEventListener("drop", (e) => {
      e.preventDefault();
      slot.classList.remove("drag-over");
      const id = importDragTrack ?? Number(e.dataTransfer.getData("text/plain"));
      if (!Number.isFinite(id)) return;
      assignTrackToChannel(id, ch);
      renderImportTracks();
      renderMidiAssign();
      scheduleImportApply();
    });
    slot.addEventListener("click", () => {
      if (midiDraft.slots[ch] == null) return;
      clearChannel(ch);
      renderImportTracks();
      renderMidiAssign();
      scheduleImportApply();
    });
  });
  layoutMidiAssign();
}

function viewGeom(wide) {
  const boxTop = wide ? 248 : 466;
  const shift = boxTop - 248;
  return {
    chassisH: wide ? 440 : 658,
    boxTop,
    panelH: wide ? 262 : 480,
    encY: 352 + (wide ? 0 : shift),
    padY: 266 + (wide ? 0 : shift),
    matrixBox: wide ? { x: 12, y: 8, w: 456, h: 232 } : { x: 12, y: 12, w: 456, h: 456 },
    encX: [75, 185, 295, 405],
    t1x: 60,
    t2x: 420,
    t3x: 420,
    t3y: null,
  };
}

let mobileLayout = null;

function layoutMidiAssign() {
  if (mobileLayout) {
    const { matrixH, matrixTop, totalH } = mobileLayout;
    midiAssign.querySelectorAll(".midi-slot").forEach((slot) => {
      const y = Number(slot.dataset.ch) + 1;
      const top = (matrixTop || 0) + (16 - y + 0.5) * (matrixH / 16);
      slot.style.top = `${(top / totalH) * 100}%`;
    });
    return;
  }
  const wide = device.cols() > 16;
  const { chassisH, matrixBox } = viewGeom(wide);
  midiAssign.querySelectorAll(".midi-slot").forEach((slot) => {
    slot.style.top = midiSlotTop(Number(slot.dataset.ch), matrixBox, chassisH);
  });
}

function renderImportTracks() {
  if (!midiDraft) return;
  const assigned = trackToChannelMap();
  importTracks.innerHTML = midiDraft.tracks.map((t) => {
    const voice = assigned.get(t.id) || 0;
    const badge = voice
      ? `<span class="voice-badge">CH${voice}</span>`
      : `<span class="voice-badge skip">—</span>`;
    return `<li data-id="${t.id}" draggable="true" class="${voice ? "" : "dim"}">
      <span class="grip" aria-hidden="true"></span>
      <span class="swatch" style="background:${t.color}" aria-hidden="true"></span>
      <div class="track-description"><span class="name" id="track-name-${t.id}">${htmlText(t.name)}</span><span class="track-instrument">${htmlText(t.percussion ? "Drums" : t.instrument || t.role)}</span></div>
      ${badge}
      <label class="track-assign">
        <span class="sr-only">Assign ${htmlText(t.name)}</span>
        <select data-assign="${t.id}" aria-labelledby="track-name-${t.id}">
          <option value="">Unassigned</option>
          ${MIDI_ASSIGN_CHS.map((ch) => `<option value="${ch}" ${voice === ch ? "selected" : ""}>${htmlText(midiVoiceLabel(ch))}</option>`).join("")}
        </select>
      </label>
      <span class="count">${t.noteCount}</span>
    </li>`;
  }).join("");

  importTracks.querySelectorAll("li").forEach((li) => {
    const id = Number(li.dataset.id);
    li.addEventListener("dragstart", (e) => {
      importDragTrack = id;
      li.classList.add("dragging");
      e.dataTransfer.effectAllowed = "copy";
      e.dataTransfer.setData("text/plain", String(id));
    });
    li.addEventListener("dragend", () => {
      importDragTrack = null;
      li.classList.remove("dragging");
      midiAssign.querySelectorAll(".midi-slot").forEach((el) => el.classList.remove("drag-over"));
    });
    const sel = li.querySelector("select[data-assign]");
    sel?.addEventListener("change", () => {
      const ch = Number(sel.value);
      if (!ch) {
        const prev = channelOfTrack(id);
        if (prev) clearChannel(prev);
      } else {
        assignTrackToChannel(id, ch);
      }
      renderImportTracks();
      renderMidiAssign();
      scheduleImportApply();
    });
  });
}

function channelOfTrack(trackId) {
  if (!midiDraft) return 0;
  for (const ch of MIDI_ASSIGN_CHS) {
    if (midiDraft.slots[ch] === trackId) return ch;
  }
  return 0;
}

function currentImportParams() {
  const offset = Number(importOffset.value);
  return {
    bpm: Number(importBpm.value) || midiDraft?.bpm || 120,
    sub: Number(importSub.value) || 16,
    offset: Number.isFinite(offset) ? offset : 0,
    transpose: importTranspose.checked,
    overlap: importOverlap.checked,
  };
}

function applyImportNow() {
  if (!midiDraft || sdBusy) return false;
  // A file selected during the startup animation must not silently disappear.
  if (device.mode() === "boot") {
    importSend.disabled = true;
    clearTimeout(importTimer);
    importTimer = setTimeout(applyImportNow, 100);
    return false;
  }
  importSend.disabled = sdBusy;
  const { bpm, sub, offset, transpose, overlap } = currentImportParams();
  syncBpmReadout();
  let grid = mapNotesToGrid(midiDraft.notes, bpm, sub, offset, transpose);
  const toCh = trackToChannelMap();
  grid = filterOverlappingNotes(grid, "highest", toCh, overlap);
  const enabled = [...toCh.keys()];
  importPageCols = device.cols();
  const window = selectMidiPageWindow(grid, importStartPage.value, importPageCols, MIDI_SUBPATTERN_STEPS * MIDI_SUBPATTERN_COUNT);
  importStartPage.max = String(window.maxStartPage);
  importStartPage.value = String(window.startPage);
  importStartPage.disabled = window.maxStartPage === 1;
  const rawCount = window.notes.filter((n) => toCh.has(n.track)).length;
  const banks = buildMidiSubpatterns(window.notes, toCh, transpose);
  const count = banks.reduce((sum, cells) => sum + cells.length, 0);
  const preview = Math.min(Number(importSubpattern.value) || 0, banks.length - 1);
  importSubpattern.innerHTML = banks.map((_, i) => `<option value="${i}">${String.fromCharCode(65 + i)}</option>`).join("");
  importSubpattern.value = String(preview);
  importSubpattern.disabled = banks.length === 1;
  midiDraft.subpatterns = banks;
  const unassigned = midiDraft.tracks.filter(t => !toCh.has(t.id));
  const manualDrums = midiDraft.tracks.filter(t => !t.percussion && toCh.get(t.id) <= 5);
  importMapping.textContent = [
    unassigned.length ? `${unassigned.length} unassigned ${unassigned.length === 1 ? "part" : "parts"}.` : "All parts assigned.",
    manualDrums.length ? `Check melodic parts on drum voices: ${manualDrums.map(t => t.name).join(", ")}.` : "",
  ].filter(Boolean).join(" ");
  const voices = toCh.size;
  importMeta.textContent = `${midiDraft.name} · ${count}/${rawCount} notes · ${voices} voices`;
  importStartLabel.textContent = `Start page ${window.startPage} / ${window.totalPages}`;
  midiDraft.grid = grid;
  if (!enabled.length) {
    setImportErr("Drop at least one track onto a voice slot.");
    importSend.disabled = true;
    return false;
  }
  setImportErr("");
  device.importMidiBanks(banks, bpm, preview);
  return true;
}

function scheduleImportApply() {
  clearTimeout(importTimer);
  importTimer = setTimeout(applyImportNow, 60);
}

function resetImportToMidi() {
  if (!midiDraft) return;
  importBpm.value = midiDraft.bpm;
  importSub.value = "16";
  importOffset.value = "0";
  importStartPage.value = "1";
  importSubpattern.value = "0";
  importTransferStatus.textContent = "";
  importTranspose.checked = false;
  importOverlap.checked = false;
  midiDraft.tracks = midiDraft.originalTracks.map((t) => ({ ...t }));
  midiDraft.slots = defaultSlots(midiDraft.tracks);
  renderImportTracks();
  renderMidiAssign();
  syncBpmReadout();
  syncOffsetReadout();
  applyImportNow();
}

async function loadMidiFile(file, signal) {
  if (!file) return;
  if (!signal) bitMidiBrowser.cancelLoad();
  const loadId = ++midiLoadId;
  clearTimeout(importTimer);
  setImportErr("");
  try {
    const { notes, tracks, bpm } = await parseMidiFile(file);
    if (loadId !== midiLoadId || signal?.aborted) return false;
    if (!tracks.length) throw new Error("No note tracks in this file.");
      midiDraft = {
      name: file.name,
      notes,
      tracks: tracks.map((t) => ({ ...t })),
      originalTracks: tracks.map((t) => ({ ...t })),
      bpm,
      slots: defaultSlots(tracks),
      grid: [],
    };
    importDropLabel.textContent = file.name;
    importBpm.value = bpm;
    importSub.value = "16";
    importOffset.value = "0";
    importStartPage.value = "1";
    importSubpattern.value = "0";
    importTransferStatus.textContent = "";
    importTranspose.checked = false;
    importOverlap.checked = false;
    importSettings.hidden = false;
    syncBpmReadout();
    syncOffsetReadout();
    renderImportTracks();
    renderMidiAssign();
    applyImportNow();
    return true;
  } catch (err) {
    if (loadId !== midiLoadId || signal?.aborted) return false;
    midiDraft = null;
    importSettings.hidden = true;
    midiAssign.hidden = true;
    midiAssign.classList.remove("on");
    setImportErr(err?.message || "Could not read that MIDI file.");
    return false;
  }
}

loadTrack.addEventListener("click", () => {
  closeImport();
  closeSeq1();
  loadTrackSub.hidden = !loadTrackSub.hidden;
  loadTrack.classList.toggle("on", !loadTrackSub.hidden);
  loadTrack.setAttribute("aria-expanded", String(!loadTrackSub.hidden));
});
loadTrackSub.querySelectorAll("button").forEach((btn) => {
  const demo = STUDIO[Number(btn.dataset.track)-1];
  btn.addEventListener("click", () => chooseKit(demo.slot, demo));
});

importMidiBtn.addEventListener("click", () => openImport());
importBack.addEventListener("click", () => closeImport());
importDrop.addEventListener("click", () => importFile.click());
importFile.addEventListener("change", () => {
  const file = importFile.files?.[0];
  if (file) loadMidiFile(file);
  importFile.value = "";
});
["dragenter", "dragover"].forEach((type) => {
  importDrop.addEventListener(type, (e) => {
    e.preventDefault();
    importDrop.classList.add("on");
  });
});
["dragleave", "drop"].forEach((type) => {
  importDrop.addEventListener(type, (e) => {
    e.preventDefault();
    importDrop.classList.remove("on");
  });
});
importDrop.addEventListener("drop", (e) => {
  const file = [...(e.dataTransfer?.files || [])].find((f) => /\.midi?$/i.test(f.name));
  if (file) loadMidiFile(file);
  else setImportErr("Drop a .mid file.");
});
importBpm.addEventListener("input", () => { syncBpmReadout(); scheduleImportApply(); });
importSub.addEventListener("change", scheduleImportApply);
importStartPage.addEventListener("input", scheduleImportApply);
importSubpattern.addEventListener("change", applyImportNow);
importOffset.addEventListener("input", () => { syncOffsetReadout(); scheduleImportApply(); });
importTranspose.addEventListener("change", scheduleImportApply);
importOverlap.addEventListener("change", scheduleImportApply);
importReset.addEventListener("click", resetImportToMidi);
document.querySelector("#import-reset-sounds").addEventListener("click", () => device.resetSoundDefaults());

// --- Sequencer One backup ZIP (gate + pitch → patterns) ---------------
const importSeq1Btn = document.querySelector("#import-seq1");
const seq1Layer = document.querySelector("#seq1-layer");
const seq1Back = document.querySelector("#seq1-back");
const seq1Drop = document.querySelector("#seq1-drop");
const seq1File = document.querySelector("#seq1-file");
const seq1DropLabel = document.querySelector("#seq1-drop-label");
const seq1Settings = document.querySelector("#seq1-settings");
const seq1Meta = document.querySelector("#seq1-meta");
const seq1List = document.querySelector("#seq1-list");
const seq1Ch = document.querySelector("#seq1-ch");
const seq1Save = document.querySelector("#seq1-save");
const seq1SaveAll = document.querySelector("#seq1-save-all");
const seq1Err = document.querySelector("#seq1-err");

let seq1Draft = null;
let seq1Selected = -1;

function setSeq1Err(msg) {
  seq1Err.hidden = !msg;
  seq1Err.textContent = msg || "";
}

function closeSeq1() {
  seq1Layer.hidden = true;
  importSeq1Btn.classList.remove("on");
  if (importLayer.hidden && sdLayer?.hidden) jumpHome.hidden = false;
}

function openSeq1() {
  closeLoadTrack();
  closeImport();
  closeSdPanel();
  jumpHome.hidden = true;
  seq1Layer.hidden = false;
  importSeq1Btn.classList.add("on");
  seq1Back.focus();
}

function seq1Channel() {
  return Number(seq1Ch.value) || 11;
}

function applySeq1Pattern(index) {
  if (!seq1Draft) return;
  const pattern = seq1Draft.patterns[index];
  if (!pattern) return;
  seq1Selected = index;
  const { cells, pages } = patternToImportCells(pattern, { channel: seq1Channel() });
  device.importMidi(cells, seq1Draft.bpm);
  const pageTxt = !pages.length ? "no pages" : pages.length === 1 ? `page ${pages[0]}` : `pages ${pages[0]}–${pages[pages.length - 1]}`;
  seq1Meta.textContent = `${seq1Draft.name} · ${pattern.id} · ${pattern.noteCount}/${pattern.length} steps · ${pageTxt} · ${seq1Draft.bpm} BPM`;
  renderSeq1List();
  setSeq1Err("");
}

function renderSeq1List() {
  if (!seq1Draft) return;
  seq1List.innerHTML = seq1Draft.patterns.map((p, i) => {
    const dim = p.noteCount ? "" : "dim";
    const on = i === seq1Selected ? "selected" : "";
    return `<li data-i="${i}" class="${dim} ${on}" role="button" tabindex="0">
      <span class="name">${p.id}</span>
      <span class="count">${p.noteCount}/${p.length}</span>
    </li>`;
  }).join("");
  seq1List.querySelectorAll("li").forEach((li) => {
    const i = Number(li.dataset.i);
    const go = () => applySeq1Pattern(i);
    li.addEventListener("click", go);
    li.addEventListener("keydown", (ev) => {
      if (ev.key === "Enter" || ev.key === " ") { ev.preventDefault(); go(); }
    });
  });
  seq1Save.disabled = seq1Selected < 0;
  seq1SaveAll.disabled = !seq1Draft.patterns.length;
}

function downloadBlob(filename, blob) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = filename;
  a.click();
  URL.revokeObjectURL(a.href);
}

function seq1PatternFilename(id) {
  return `${id}.txt`;
}

async function loadSeq1Zip(file) {
  if (!file) return;
  setSeq1Err("");
  try {
    const draft = await parseSequencerOneZip(file);
    if (!draft.patterns.length) throw new Error("No patterns in this backup.");
    seq1Draft = draft;
    seq1Selected = -1;
    seq1DropLabel.textContent = file.name;
    seq1Settings.hidden = false;
    const withNotes = draft.patterns.filter((p) => p.noteCount).length;
    seq1Meta.textContent = `${draft.name} · ${withNotes}/${draft.patterns.length} patterns · ${draft.bpm} BPM`;
    renderSeq1List();
    const first = draft.patterns.findIndex((p) => p.noteCount);
    if (first >= 0) applySeq1Pattern(first);
  } catch (err) {
    seq1Draft = null;
    seq1Selected = -1;
    seq1Settings.hidden = true;
    seq1Save.disabled = true;
    seq1SaveAll.disabled = true;
    setSeq1Err(err?.message || "Could not read that Sequencer One ZIP.");
  }
}

importSeq1Btn.addEventListener("click", () => openSeq1());
seq1Back.addEventListener("click", () => closeSeq1());
seq1Drop.addEventListener("click", () => seq1File.click());
seq1File.addEventListener("change", () => {
  const file = seq1File.files?.[0];
  if (file) loadSeq1Zip(file);
  seq1File.value = "";
});
["dragenter", "dragover"].forEach((type) => {
  seq1Drop.addEventListener(type, (e) => {
    e.preventDefault();
    seq1Drop.classList.add("on");
  });
});
["dragleave", "drop"].forEach((type) => {
  seq1Drop.addEventListener(type, (e) => {
    e.preventDefault();
    seq1Drop.classList.remove("on");
  });
});
seq1Drop.addEventListener("drop", (e) => {
  const file = [...(e.dataTransfer?.files || [])].find((f) => /\.zip$/i.test(f.name));
  if (file) loadSeq1Zip(file);
  else setSeq1Err("Drop a Sequencer One .zip backup.");
});
seq1Ch.addEventListener("change", () => {
  if (seq1Selected >= 0) applySeq1Pattern(seq1Selected);
});
seq1Save.addEventListener("click", () => {
  if (!seq1Draft || seq1Selected < 0) return;
  const pattern = seq1Draft.patterns[seq1Selected];
  const flat = patternToFlatCells(pattern, { channel: seq1Channel() });
  const bytes = encodePatternFile(flat, { bpm: seq1Draft.bpm });
  downloadBlob(seq1PatternFilename(pattern.id), new Blob([bytes], { type: "application/octet-stream" }));
});
seq1SaveAll.addEventListener("click", async () => {
  if (!seq1Draft?.patterns.length) return;
  const zip = new JSZip();
  const ch = seq1Channel();
  for (const pattern of seq1Draft.patterns) {
    if (!pattern.noteCount) continue;
    const flat = patternToFlatCells(pattern, { channel: ch });
    zip.file(seq1PatternFilename(pattern.id), encodePatternFile(flat, { bpm: seq1Draft.bpm }));
  }
  const blob = await zip.generateAsync({ type: "blob" });
  const base = (seq1Draft.name || "seq1").replace(/\.zip$/i, "");
  downloadBlob(`${base}-toern-patterns.zip`, blob);
});

// --- Transfer SIM<>DEVICE (sidebar: pattern RAM + SD files) ------------
const TEENSY_VID = 0x16c0;
const TEENSY_MIDI_PID = 0x0489;
const transferOpen = document.querySelector("#transfer-open");
const sdLayer = document.querySelector("#sd-layer");
const sdBack = document.querySelector("#sd-back");
const sdDisconnect = document.querySelector("#sd-disconnect");
const sdStatus = document.querySelector("#sd-status");
const sdPush = document.querySelector("#sd-push");
const sdPullSlot = document.querySelector("#sd-pull-slot");
const sdPull = document.querySelector("#sd-pull");
const sdCrumbs = document.querySelector("#sd-crumbs");
const sdList = document.querySelector("#sd-list");
const sdUpload = document.querySelector("#sd-upload");
const sdUploadFile = document.querySelector("#sd-upload-file");
const sdErr = document.querySelector("#sd-err");
const sdXfer = document.querySelector("#sd-xfer");
const xferModal = document.querySelector("#xfer-modal");
const xferText = document.querySelector("#xfer-modal-text");
const xferOk = document.querySelector("#xfer-ok");
const xferCancel = document.querySelector("#xfer-cancel");

let sd = null;
let sdPath = "/";
let sdEntries = [];
let sdSelected = null;
let sdBusy = false;
let sdAutoConnecting = false;

function setSdErr(msg) {
  sdErr.hidden = !msg;
  sdErr.textContent = msg || "";
}

function setSdStatus(text) {
  sdStatus.textContent = text;
}

function refreshSdStatus() {
  if (sd?.connected) setSdStatus(sdPath && sdPath !== "/" ? `online · ${sdPath}` : "online");
  else if (sdAutoConnecting) setSdStatus("connecting…");
  else setSdStatus("offline");
}

function setSdBusy(on) {
  sdBusy = on;
  const live = !!(sd && sd.connected);
  sdPush.disabled = on;
  importSend.disabled = on;
  sdPullSlot.disabled = on;
  sdPull.disabled = on || !sdSelected || sdSelected.type !== "file";
  sdDisconnect.disabled = on || !live;
  sdUpload.classList.toggle("dim", on);
  refreshSdStatus();
}

function askModal(message, okLabel) {
  return new Promise((resolve) => {
    xferText.textContent = message;
    xferOk.hidden = !okLabel;
    xferOk.textContent = okLabel || "Replace";
    xferCancel.textContent = okLabel ? "Cancel" : "Close";
    xferModal.hidden = false;
    (okLabel ? xferOk : xferCancel).focus();
    const finish = (yes) => {
      xferModal.hidden = true;
      xferOk.removeEventListener("click", onOk);
      xferCancel.removeEventListener("click", onCancel);
      document.removeEventListener("keydown", onKey);
      resolve(yes);
    };
    const onOk = () => finish(true);
    const onCancel = () => finish(false);
    const onKey = (ev) => {
      if (ev.key === "Escape") finish(false);
    };
    xferOk.addEventListener("click", onOk);
    xferCancel.addEventListener("click", onCancel);
    document.addEventListener("keydown", onKey);
  });
}

function showXferError(err) {
  return askModal(err?.message || String(err), "");
}

async function pickTeensyPort() {
  const ports = await navigator.serial.getPorts();
  const infoOf = (port) => port.getInfo?.() || {};
  const midi = ports.find((port) => {
    const info = infoOf(port);
    return info.usbVendorId === TEENSY_VID && info.usbProductId === TEENSY_MIDI_PID;
  });
  if (midi) return midi;
  const teensy = ports.find((port) => infoOf(port).usbVendorId === TEENSY_VID);
  if (teensy) return teensy;
  if (ports.length === 1) return ports[0];
  return null;
}

async function ensureTeensy({ requestIfMissing = true } = {}) {
  if (!navigator.serial) throw new Error("Web Serial needs Chrome or Edge.");

  // Port open ≠ device answering. Probe first; reconnect on a dead session.
  if (sd?.connected) {
    try {
      await sd.ping();
      setSdStatus("online");
      return true;
    } catch (err) {
      sdLogReconnect(err);
      try { await sd.close(); } catch (_) {}
      sd = null;
      refreshSdStatus();
    }
  }

  let port = await pickTeensyPort();
  if (!port) {
    if (!requestIfMissing) return false;
    port = await navigator.serial.requestPort({ filters: [{ usbVendorId: TEENSY_VID }] });
  }
  if (sd) {
    try { await sd.close(); } catch (_) {}
    sd = null;
  }
  sd = new ToernSdSerial();
  sd.onDisconnect = () => {
    sd = null;
    refreshSdStatus();
    setSdBusy(false);
  };
  setSdStatus("connecting…");
  await sd.connect(port, (msg) => setSdStatus(msg || "connecting…"));
  // Prove the host↔device line is live before claiming online.
  await sd.ping();
  setSdStatus("online");
  return true;
}

function sdLogReconnect(err) {
  try {
    console.warn("[toern-sd] stale session, reconnecting:", err?.message || err);
  } catch (_) {}
}

async function dropDeadSession(err) {
  if (!/timeout|not connected|network|FAILED|ERR /i.test(String(err?.message || err))) return;
  try { if (sd) await sd.close(); } catch (_) {}
  sd = null;
  refreshSdStatus();
}

async function disconnectSd() {
  // Always allow disconnect, even mid-transfer.
  sdBusy = false;
  setSdErr("");
  sdXfer.textContent = "";
  setSdStatus("disconnecting…");
  const session = sd;
  sd = null;
  try {
    if (session) await session.close();
  } catch (_) {}
  sdEntries = [];
  sdSelected = null;
  renderSdList();
  setSdStatus("offline");
  setSdBusy(false);
}

function openSdPanel() {
  closeImport();
  closeSeq1();
  closeLoadTrack();
  jumpHome.hidden = true;
  sdLayer.hidden = false;
  transferOpen.classList.add("on");
  setSdErr("");
  sdXfer.textContent = "";
  refreshSdStatus();
  sdBack.focus();
  sdBrowse(sdPath || "/");
}

function closeSdPanel() {
  sdLayer.hidden = true;
  transferOpen.classList.remove("on");
  if (importLayer.hidden && seq1Layer?.hidden) jumpHome.hidden = false;
}

function showDraw() {
  device.jump("draw");
  canvas.focus({ preventScroll: true });
}

function renderSdCrumbs() {
  const parts = sdPath === "/" ? [] : sdPath.replace(/^\/+|\/+$/g, "").split("/");
  let html = `<button type="button" data-path="/">/</button>`;
  let acc = "";
  for (const part of parts) {
    acc += "/" + part;
    html += `<span class="sep">/</span><button type="button" data-path="${acc}">${part}</button>`;
  }
  sdCrumbs.innerHTML = html;
  sdCrumbs.querySelectorAll("button").forEach((btn) => {
    btn.addEventListener("click", () => sdBrowse(btn.dataset.path));
  });
}

function fmtSize(n) {
  if (n == null) return "";
  if (n < 1024) return `${n} B`;
  if (n < 1024 * 1024) return `${(n / 1024).toFixed(1)} K`;
  return `${(n / (1024 * 1024)).toFixed(2)} M`;
}

function renderSdList() {
  renderSdCrumbs();
  if (!sdEntries.length) {
    sdList.innerHTML = `<div class="sd-row dim" role="option" aria-disabled="true">Empty folder</div>`;
    return;
  }
  sdList.innerHTML = sdEntries.map((e, i) => {
    const sel = sdSelected && sdSelected.name === e.name && sdSelected.type === e.type;
    const icon = e.type === "dir" ? "DIR" : "FILE";
    const label = e.type === "dir"
      ? `Folder ${e.name}`
      : `File ${e.name}${e.size != null ? `, ${fmtSize(e.size)}` : ""}`;
    return `<button type="button" class="sd-row ${sel ? "selected" : ""}" role="option" aria-selected="${sel ? "true" : "false"}" data-i="${i}" aria-label="${label}">
      <span class="sd-kind" aria-hidden="true">${icon}</span>
      <span class="sd-name">${e.name}</span>
      <span class="sd-size" aria-hidden="true">${e.type === "file" ? fmtSize(e.size) : ""}</span>
    </button>`;
  }).join("");
  sdList.querySelectorAll(".sd-row[data-i]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const e = sdEntries[Number(btn.dataset.i)];
      if (!e) return;
      if (e.type === "dir") {
        sdBrowse(joinSdPath(sdPath, e.name));
        return;
      }
      sdSelected = e;
      renderSdList();
      setSdBusy(sdBusy);
    });
    btn.addEventListener("dblclick", async () => {
      const e = sdEntries[Number(btn.dataset.i)];
      if (!e || e.type !== "file") return;
      sdSelected = e;
      await loadSdFileToSim(joinSdPath(sdPath, e.name));
    });
    btn.addEventListener("keydown", (ev) => {
      if (ev.key !== "Enter") return;
      const e = sdEntries[Number(btn.dataset.i)];
      if (!e || e.type !== "file") return;
      ev.preventDefault();
      loadSdFileToSim(joinSdPath(sdPath, e.name));
    });
  });
}

async function sdBrowse(path) {
  setSdBusy(true);
  setSdErr("");
  try {
    await ensureTeensy();
    sdPath = path || "/";
    sdSelected = null;
    sdEntries = await sd.listDir(sdPath);
    renderSdList();
    setSdStatus(`online · ${sdPath}`);
  } catch (err) {
    if (err?.name !== "NotFoundError") {
      await dropDeadSession(err);
      setSdErr(err?.message || String(err));
    }
  } finally {
    setSdBusy(false);
  }
}

async function pushPatternRam() {
  if (sdBusy) return;
  const ok = await askModal("Replace the current pattern in device RAM with the sim pattern? This does not write a file.", "Replace");
  if (!ok) return;
  setSdBusy(true);
  setSdErr("");
  sdXfer.textContent = "";
  try {
    await ensureTeensy();
    const image = device.exportPatternImage();
    const bytes = encodePatternRam(image.cells, device.bpm(), image.extras);
    await sd.putPatternRam(bytes, (done, total) => {
      sdXfer.textContent = `SIM → DEVICE… ${Math.round((done / total) * 100)}%`;
    });
    sdXfer.textContent = "Device RAM updated.";
    setSdStatus("online");
    showDraw();
  } catch (err) {
    if (err?.name === "NotFoundError") return;
    await dropDeadSession(err);
    await showXferError(err);
    setSdErr(err?.message || String(err));
    sdXfer.textContent = "";
  } finally {
    setSdBusy(false);
  }
}

async function pushMidiSong() {
  if (!applyImportNow()) return;
  const banks = midiDraft.subpatterns;
  if (banks.length === 1) return pushPatternRam();
  const bpm = currentImportParams().bpm;
  const last = String.fromCharCode(64 + banks.length);
  const ok = await askModal(`Send this song across subpatterns A–${last}? This replaces A–H in the device's loaded pattern family, clears unused letters, and stops playback. The device saves the letters while stopped. PREFS → SUB-PATT must be ON.`, "Send song");
  if (!ok || sdBusy) return;
  setSdBusy(true);
  setImportErr("");
  importTransferStatus.textContent = "Connecting…";
  try {
    await ensureTeensy();
    await transferMidiSubpatterns(sd, banks, bpm, (letter, fraction) => {
      importTransferStatus.textContent = `Sending ${letter}… ${Math.round(fraction * 100)}%`;
    });
    importTransferStatus.textContent = `Sent A–${last}; unused letters cleared. A is selected. Switch letters with FN + encoder 2.`;
    setSdStatus("online");
  } catch (err) {
    const hint = /SUBP_OFF/.test(err?.message) ? "Enable PREFS → SUB-PATT on the device, then send again."
      : /ERR UNKNOWN/.test(err?.message) ? "Update device firmware to support MIDI imports across subpatterns."
      : err?.message || String(err);
    const completed = err?.completedSubpatterns || [];
    setImportErr(`${hint}${completed.length ? ` Already replaced: ${completed.join(", ")}. Send again to finish the whole song.` : ""}`);
    importTransferStatus.textContent = "Song transfer did not finish.";
    await dropDeadSession(err);
  } finally {
    setSdBusy(false);
  }
}

async function pullPatternRam() {
  if (sdBusy) return;
  const ok = await askModal("Replace the current pattern in sim RAM with the device pattern?", "Replace");
  if (!ok) return;
  setSdBusy(true);
  setSdErr("");
  sdXfer.textContent = "";
  try {
    await ensureTeensy();
    const bytes = await sd.getPatternRam((done, total) => {
      sdXfer.textContent = `DEVICE → SIM… ${Math.round((done / total) * 100)}%`;
    });
    const { cells, extras, bpm } = decodePatternRam(bytes);
    device.importPatternCells(cells, bpm, extras);
    sdXfer.textContent = `Sim RAM updated${bpm ? ` @ ${bpm.toFixed(1)} BPM` : ""}.`;
    setSdStatus("online");
    showDraw();
  } catch (err) {
    if (err?.name === "NotFoundError") return;
    await dropDeadSession(err);
    await showXferError(err);
    setSdErr(err?.message || String(err));
    sdXfer.textContent = "";
  } finally {
    setSdBusy(false);
  }
}

async function loadSdFileToSim(remote) {
  setSdBusy(true);
  setSdErr("");
  sdXfer.textContent = "";
  try {
    await ensureTeensy();
    const bytes = await sd.getBytes(remote, (done, total) => {
      sdXfer.textContent = `Reading ${remote}… ${Math.round((done / total) * 100)}%`;
    });
    const pattern = decodePatternFile(bytes);
    const family = /^patterns\/(\d+)\/\1(?:-[B-H])?\.txt$/i.exec(remote.replace(/^\//,""));
    const siblings=[];
    if (family) {
      const prefix=family[1];
      for (const entry of sdEntries) {
        if (entry.type!=="file" || !new RegExp(`^${prefix}(?:-[B-H])?\\.txt$`,"i").test(entry.name)) continue;
        const path=joinSdPath(sdPath,entry.name);
        if (path===remote) continue;
        siblings.push(decodePatternFile(await sd.getBytes(path)));
      }
    }
    device.importPatternFile(pattern,siblings);
    const { bpm } = pattern;
    sdXfer.textContent = `Loaded ${remote} into sim${bpm ? ` @ ${bpm.toFixed(1)} BPM` : ""}.`;
    showDraw();
  } catch (err) {
    if (err?.name !== "NotFoundError") {
      await dropDeadSession(err);
      setSdErr(err?.message || String(err));
    }
    sdXfer.textContent = "";
  } finally {
    setSdBusy(false);
  }
}

async function uploadSdFiles(files) {
  if (!files?.length) return;
  setSdBusy(true);
  setSdErr("");
  try {
    await ensureTeensy();
    for (const file of files) {
      const remote = joinSdPath(sdPath, file.name);
      const buf = new Uint8Array(await file.arrayBuffer());
      await sd.putBytes(remote, buf, (done, total) => {
        sdXfer.textContent = `Uploading ${file.name}… ${Math.round((done / total) * 100)}%`;
      });
    }
    sdXfer.textContent = `Uploaded ${files.length} file(s).`;
    await sdBrowse(sdPath);
  } catch (err) {
    if (err?.name !== "NotFoundError") {
      await dropDeadSession(err);
      setSdErr(err?.message || String(err));
    }
  } finally {
    setSdBusy(false);
  }
}

transferOpen.addEventListener("click", () => openSdPanel());
sdBack.addEventListener("click", () => closeSdPanel());
sdDisconnect.addEventListener("click", () => disconnectSd());
sdPush.addEventListener("click", () => pushPatternRam());
importSend.addEventListener("click", () => {
  clearTimeout(importTimer);
  pushMidiSong();
});
sdPullSlot.addEventListener("click", () => pullPatternRam());
sdPull.addEventListener("click", () => {
  if (!sdSelected || sdSelected.type !== "file") return;
  loadSdFileToSim(joinSdPath(sdPath, sdSelected.name));
});
sdUpload.addEventListener("click", () => {
  if (sdBusy) return;
  sdUploadFile.click();
});
sdUploadFile.addEventListener("change", () => {
  const files = [...(sdUploadFile.files || [])];
  sdUploadFile.value = "";
  if (files.length) uploadSdFiles(files);
});
renderSdList();
setSdBusy(false);

const HELP = {
  draw: "Draw is the grid. Move with the encoders, Enter paints a note, Space plays. Hold T3 to record into the current voice when REC→TRIG is INST. SENS waits 3 seconds first. D clears this page. T1 enters single mode on the current row. T2 opens the main menu. With SUB-PATT on, hold M and turn encoder 2 to choose a bank. Encoder 3 selects the page. Release M to switch.",
  empty: "New empty pattern clears all notes and effects (ETC → RSET → FULL), then returns to Draw.",
  single: "Single mode is one voice, and each row is a pitch. Enter paints that voice. On the bottom row, hold Tab to generate a pattern. D clears only this voice. T1 returns to draw.",
  filter: "Samples have TIME and DLAY/VOL/TRIG; VOL is -16 silence, 0 unity, +16 double gain; TRIG is MONO or MULT. Filter shapes the current voice. The four encoders are the controls on this page. T2 moves to the next filter page. T1 leaves. T3 resets this page.",
  menu: "Main menu. Encoder 4 moves through the pages, Enter opens the one you are on. T2 or Esc leaves.",
  wav: "Load a sample onto this voice. Encoder 4 moves through folders and files, Enter opens a folder or loads the file. Q/W and R/T trim the sample, Tab previews it. T3 records from the mic.",
  rec: "Mic record. Encoder 2 starts the take, encoder 3 stops it or plays it back, encoder 4 leaves. The recording replaces this voice.",
  recs: "Input selects Line or Mic. Trigger controls fast recording. INST starts when you hold Touch 3. SENS waits three seconds first.",
  bpm: "Tempo. Encoder 4 sets the BPM. Tap T3 to set the tempo by hand.",
  velocity: "Velocity of the note under the cursor: encoder 1 is level, 2 is probability, 3 is condition, 4 is voice volume. Enter leaves.",
  dat: "Save or load a pattern. Encoder 4 picks the slot. Encoder 1 loads it, encoder 2 saves it. An empty slot opens NEW.",
  new: "NEW writes a pattern. Encoder 1 loads it. Encoder 2 sets how many pages (not on BLNK). Encoder 3 picks BLNK, TECH, HIPH, DNB, HOUS, DEEP, or AMBT. Encoder 4 goes back to FILE.",
  kit: "Load a sound pack onto the eight voices. Encoder 4 picks the pack, encoder 2 loads it.",
  song: "Song arranges patterns in order. Encoder 4 moves through the song, encoder 2 picks the pattern. Encoder 3 starts the song.",
  look: "Turn encoder 4 to browse preferences. Open Advanced for matrix layout, color and output settings. In Swap, encoders 2 and 3 select voices. Hold either while turning to shift octaves, then press encoder 4 to exchange notes.",
  vol: "Turn encoder 4 to browse output settings. Main uses encoder 2 for preview volume and encoder 3 for headphone volume. Gain uses encoders 1–3 for the mix groups. Preview sets the sample audition mode.",
  midi: "MIDI runs over USB. Use Send to choose clock, notes or both, and Transport to receive or send Start and Stop. Select a USB MIDI output in the sidebar.",
  pset: "PSET stores this synth voice’s filters. Encoder 4 selects 1–99, encoder 1 loads, encoder 2 saves, encoder 4 short exits. Loading or saving also returns to the grid. Slots are separate for voices 11, 13 and 14.",
  touchy: "KITTY: pads 1–5 play voices 1–5 (keyboard 1–5). Knobs 1–4 control the last played voice: pitch, velocity, reverb (voices 1, 2 and 4), highpass. Channel volume stays full. Click to choose voices 1–4 samples. Hold knob 1 to fast-record into the last played voice; release to stop. Hold knob 3 for the last played voice’s filter, or knob 4 to return to Apps.",
  mode: "Sequencer settings. Turn encoder 4 to select FLOW, P-MODE, LOOP, V-MODE or CHILD.",
  apps: "Turn encoder 4 to select an app. Press to open. Hold to return to the device menu.",
  agen: "Agent changes the arrangement as the pattern plays. Turn encoders 1–3 to change scale, density and motion. Press encoder 4 to start or stop.",
  looper: "Select a voice with encoder 1 and a loop length with encoder 4. Press encoder 3 to play. Touch 4 arms a recording and Touch 3 opens options.",
  etc: "Turn encoder 4 to browse system settings. In Sets, encoder 1 selects a slot and encoder 2 selects an action. Press encoder 3 to apply it.",
  adv: "Turn encoder 4 to browse advanced preferences. Matrix selects 16×16 or 32×16 and the panel orientation. Mutes sets which voices are heard in custom full mute.",
  shift: "Shift moves the current voice. Encoder 4 moves it in time, encoder 1 moves it in pitch, encoder 2 moves only this page. Esc leaves.",
  boot: "The device is starting.",
};

const helpEl = document.querySelector("#jump-help");
let helpMode = "";
let ledLookGen = 0;
const crosshair = document.querySelector(".crosshair");
function markVoice() {
  if (midiDraft && importPageCols !== device.cols()) applyImportNow();
  const ch = device.voice();
  document.querySelectorAll(".voice").forEach((btn) => {
    const n = Number(btn.dataset.ch);
    const on = n === ch;
    btn.classList.toggle("on", on);
    btn.classList.toggle("muted", device.muted(n));
    btn.setAttribute("aria-pressed", on ? "true" : "false");
  });
  const selectedKit = device.loadedKit();
  for (const button of kitButtons) {
    const pressed = String(Number(button.dataset.kit) === selectedKit);
    if (button.getAttribute("aria-pressed") !== pressed) button.setAttribute("aria-pressed", pressed);
  }
  const mode = device.mode();
  const singleBtn = document.querySelector('.mobile-shortcuts [data-shortcut="single"]');
  if (singleBtn) singleBtn.textContent = mode === "single" ? "Back" : "Single";
  const clearBtn = document.querySelector('.mobile-shortcuts [data-shortcut="clear"]');
  if (clearBtn) clearBtn.disabled = mode !== "draw" && mode !== "single";
  document.querySelector(".soon").hidden = !device.soon();
  document.querySelector(".voices").classList.toggle("on", mode === "draw" || mode === "single" || mode === "filter");
  refreshAssistive(false);
  document.querySelectorAll(".jump button[data-jump]").forEach((btn) => {
    const on = btn.dataset.jump === mode || (btn.dataset.jump === "settings-menu" && mode === "menu");
    btn.classList.toggle("on", on);
    btn.setAttribute("aria-pressed", on ? "true" : "false");
  });
  document.querySelectorAll(".mobile-shortcuts [data-shortcut]").forEach(btn => {
    btn.hidden = mode === "touchy" && btn.dataset.shortcut !== "menu";
  });
  document.querySelectorAll(".pad[data-touch]").forEach(pad => {
    const id = Number(pad.dataset.touch), touchy = mode === "touchy";
    const key = ["", "E", "P", ".", "X", "M"][id];
    const label = touchy ? `Voice ${id}` : ["", "Singlemode + Exit", "Menu", "Hold to record", "Audition", "FN"][id];
    pad.querySelector(".io-label").textContent = label;
    pad.setAttribute("aria-label", `Touch ${id}, key ${key}, ${label}`);
    pad.style.outline = touchy ? `1px solid rgb(${TOUCHY_COLORS[id - 1].join(",")})` : "";
    pad.title = `Touch ${id} (${key}): ${label}`;
  });
  if (mode !== helpMode) {
    helpMode = mode;
    document.querySelector("#matrix").setAttribute("aria-label", mode === "touchy"
      ? "TOUCHY instrument. Focus here for device keys. Keys 1–5 play voices 1–5. Hold Enter for the main menu."
      : "TŒRN grid. Focus here for device keys. Arrow keys move, Enter paints, Space plays.");
    helpEl.textContent = HELP[mode] || "Esc leaves this screen.";
    device.announceState();
  }
  const cols = device.cols();
  const wide = cols > 16;
  document.querySelector("#device")?.classList.toggle("device--v1", !wide);
  document.querySelector("#device")?.classList.toggle("device--v2", wide);
  const ledGen = wide ? 2 : 1;
  if (ledGen !== ledLookGen) {
    ledLookGen = ledGen;
    applyLedPreset(ledGen);
  }
  const compact = document.documentElement.classList.contains("mobile-ui");
  const chassis = document.querySelector(".chassis");
  const bed = document.querySelector(".matrix-bed");
  const panel = document.querySelector(".panel");
  const box = document.querySelector(".box");
  const t1 = document.querySelector('.pad[data-touch="1"]');
  const t2 = document.querySelector('.pad[data-touch="2"]');
  const t3 = document.querySelector('.pad[data-touch="3"]');
  const t4 = document.querySelector('.pad[data-touch="4"]');
  const t5 = document.querySelector('.pad[data-touch="5"]');
  if (compact) {
    const wrapEl = chassis.closest(".chassis-wrap");
    wrapEl.style.maxWidth = "";
    const fit = (width) => {
      const UW = 480;
      const padR = UW * 0.017;
      const encR = UW * 0.05;
      const edge = UW * 0.062;
      const vGap = UW * 0.02;
      const topPad = 10;
      const botPad = 12;
      const tYu0 = topPad + padR;
      const encYu0 = tYu0 + padR + vGap + encR;
      const t3Yu0 = encYu0 + encR + vGap + padR;
      const deckU0 = t3Yu0 + padR + botPad;
      const deckScale = 0.85 * 0.7 * 1.1;
      const tYu = tYu0 * deckScale;
      const encYu = encYu0 * deckScale;
      const t3Yu = t3Yu0 * deckScale;
      const deckU = deckU0 * deckScale;
      const bump = deckU * 0.05;
      const encExtra = deckU * 0.05;
      const encDrop = deckU * (0.02 + 0.10);
      const matrixU = wide ? UW * 0.5 : UW;
      return {
        UW, padR, encR, edge,
        tYu,
        encYu: encYu + bump + encDrop,
        t3Yu: t3Yu + bump,
        deckU: deckU + bump * 2 + encExtra,
        matrixU, bump,
      };
    };
    wrapEl.style.paddingLeft = "";
    const boxW = wrapEl.clientWidth;
    const boxH = wrapEl.clientHeight;
    const guessPlan = fit(Math.max(boxW, 1));
    const guess = boxH > 0
      ? Math.min(boxW / guessPlan.UW, boxH / (guessPlan.matrixU + guessPlan.deckU))
      : boxW / guessPlan.UW;
    const muteGap = 4;
    const edgePad = 6;
    const sideCap = Math.max(56, boxW * 0.3);
    const layoutFor = (diameter) => {
      let nextD = diameter;
      const groupOf = (diameter) => 2 * diameter + muteGap;
      let sideW = Math.ceil(groupOf(nextD) + 2 * edgePad);
      if (sideW > sideCap) {
        nextD = Math.max(8, (sideCap - muteGap - 2 * edgePad) / 2);
        sideW = Math.floor(sideCap);
      }
      const maxW = Math.max(80, boxW - sideW);
      const plan = fit(maxW);
      const scale = boxH > 0
        ? Math.min(maxW / plan.UW, boxH / (plan.matrixU + plan.deckU))
        : maxW / plan.UW;
      const chassisW = plan.UW * scale;
      const matrixH = plan.matrixU * scale;
      const deckH = plan.deckU * scale;
      const totalH = Math.min(boxH || matrixH + deckH, matrixH + deckH + Math.max(0, (boxH || 0) - matrixH - deckH));
      const deckTop = totalH - deckH;
      const encVis = chassisW * 0.05;
      const encYpx = Math.min(
        totalH - encVis - 2,
        Math.max(deckTop + encVis, deckTop + plan.encYu * scale),
      );
      const matrixPad = chassisW * 0.01;
      const availW = Math.max(1, chassisW - matrixPad * 2);
      const availH = Math.max(1, deckTop);
      const aspect = chassisW / matrixH;
      let bedW = availW;
      let bedH = bedW / aspect;
      if (bedH > availH) {
        bedH = availH;
        bedW = bedH * aspect;
      }
      const bedLeft = (chassisW - bedW) / 2;
      const bedTop = Math.max(0, (deckTop - bedH) / 2);
      const row = bedH / 16;
      return { d: nextD, sideW, plan, scale, chassisW, matrixH, deckH, totalH, deckTop, encYpx, bedW, bedH, bedLeft, bedTop, row };
    };
    let laid = layoutFor(Math.max(12, Math.min(22, (guessPlan.matrixU * guess) / 16 * 0.72)));
    for (let pass = 0; pass < 2; pass++) {
      const scaledD = Math.max(8, (laid.row || 12) * 0.85);
      if (Math.abs(scaledD - laid.d) <= 0.75) break;
      laid = layoutFor(scaledD);
    }
    const { d, sideW, plan, scale, chassisW, deckH, totalH, deckTop, encYpx, bedW, bedH, bedLeft, bedTop } = laid;
    const voiceRight = Math.max(0, (sideW - (2 * d + muteGap)) / 2);
    document.documentElement.style.setProperty("--voice-d", `${d}px`);
    document.documentElement.style.setProperty("--voice-row", `${laid.row}px`);
    document.documentElement.style.setProperty("--mute-gap", `${muteGap}px`);
    document.documentElement.style.setProperty("--voice-gap", `${voiceRight}px`);
    document.documentElement.style.setProperty("--quicknav-w", `${sideW}px`);
    chassis.style.aspectRatio = "auto";
    chassis.style.width = `${chassisW}px`;
    chassis.style.height = `${totalH}px`;
    panel.style.height = `${deckTop}px`;
    box.style.top = `${deckTop}px`;
    bed.style.left = `${bedLeft}px`;
    bed.style.top = `${bedTop}px`;
    bed.style.width = `${bedW}px`;
    bed.style.height = `${bedH}px`;
    const padVis = chassisW * 0.012;
    const encVis = chassisW * 0.05;
    const t1x = Math.max(padVis + 4, (plan.edge + plan.padR) * scale);
    const t2x = Math.min(chassisW - padVis - 4, chassisW - (plan.edge + plan.padR) * scale);
    const tY = deckTop + plan.tYu * scale;
    const t3Y = Math.min(totalH - padVis - 2, deckTop + plan.t3Yu * scale);
    t1.style.left = `${t1x}px`;
    t2.style.left = `${t2x}px`;
    t3.style.left = `${t2x}px`;
    t1.style.top = `${tY}px`;
    t2.style.top = `${tY}px`;
    t3.style.top = `${t3Y}px`;
    const shelf = document.querySelector(".touch-shelf");
    const split = Math.min(tY + padVis + 4 + plan.bump * scale, encYpx - encVis - 2);
    shelf.style.top = `${deckTop}px`;
    shelf.style.height = `${Math.max(0, split - deckTop)}px`;
    const encLeft = Math.max(encVis + 2, t1x + padVis + encVis + chassisW * 0.02);
    const encRight = Math.min(chassisW - encVis - 2, t2x - padVis - encVis - chassisW * 0.02);
    const encoderSpan = Math.max(encRight - encLeft, 0);
    t4.style.left = `${encLeft + encoderSpan / 6}px`;
    t5.style.left = `${encLeft + encoderSpan * 5 / 6}px`;
    const auxPadRadius = Math.max(26, Math.min(chassisW * 0.07, 34)) / 2;
    t4.style.top = t5.style.top = `${(deckTop + encYpx - encVis) / 2 + auxPadRadius * 1.5}px`;
    document.querySelectorAll(".encoder").forEach((el, i) => {
      const span = encoderSpan;
      el.style.left = `${encLeft + (span * i) / 3}px`;
      el.style.top = `${encYpx}px`;
    });
    document.querySelectorAll(".voice").forEach((btn) => {
      const row = Number(btn.dataset.ch) + 1;
      btn.style.top = `${bedTop + (16 - row + 0.5) * (bedH / 16)}px`;
    });
    const logo = document.querySelector(".quicknav-logo");
    logo.style.top = `${encYpx}px`;
    const shortcuts = document.querySelector(".mobile-shortcuts");
    // Keep shortcut buttons below the encoders, leaving the upper deck for pads.
    const bandLeft = Math.max(8, chassisW * 0.025);
    const bandWidth = Math.max(0, t2x - 30 - bandLeft);
    const shelfH = Math.max(0, split - deckTop);
    const bandH = Math.min(28, Math.max(20, shelfH - 6));
    const bandTop = Math.min(totalH - bandH - 2, t3Y - bandH / 2);
    shortcuts.hidden = false;
    shortcuts.style.left = `${bandLeft}px`;
    shortcuts.style.width = `${bandWidth}px`;
    shortcuts.style.top = `${bandTop}px`;
    shortcuts.style.height = `${bandH}px`;
    mobileLayout = { matrixH: bedH, matrixTop: bedTop, totalH };
  } else {
    mobileLayout = null;
    const shortcuts = document.querySelector(".mobile-shortcuts");
    shortcuts.hidden = true;
    shortcuts.style.left = "";
    shortcuts.style.width = "";
    shortcuts.style.top = "";
    shortcuts.style.height = "";
    chassis.parentElement.style.paddingLeft = "";
    const g = viewGeom(wide);
    const { chassisH, boxTop, panelH, encY, padY, matrixBox, encX, t1x, t2x, t3x } = g;
    chassis.closest(".chassis-wrap").style.maxWidth = `${Math.max(1, (window.innerHeight - 112) * 480 / chassisH + 24)}px`;
    const shift = boxTop - 248;
    const pyNow = (y) => `${(y / chassisH) * 100}%`;
    chassis.style.aspectRatio = `480 / ${chassisH}`;
    chassis.style.width = "";
    chassis.style.height = "";
    panel.style.height = pyNow(panelH);
    box.style.top = pyNow(boxTop);
    bed.style.left = px(matrixBox.x);
    bed.style.top = pyNow(matrixBox.y);
    bed.style.width = px(matrixBox.w);
    bed.style.height = pyNow(matrixBox.h);
    document.querySelectorAll(".encoder").forEach((el, i) => {
      el.style.top = pyNow(encY);
      el.style.left = px(encX[i]);
    });
    t1.style.top = pyNow(padY);
    t2.style.top = pyNow(padY);
    t1.style.left = px(t1x);
    t2.style.left = px(t2x);
    t3.style.left = px(t3x);
    t3.style.top = "";
    t4.style.left = px((encX[0] + encX[1]) / 2);
    t5.style.left = px((encX[2] + encX[3]) / 2);
    const encoderRimTop = encY - 480 * 0.06417;
    t4.style.top = t5.style.top = pyNow((boxTop + encoderRimTop) / 2 + 480 * 0.025 * 1.5);
    document.querySelectorAll(".io--l, .io--r").forEach((el) => {
      const base = Number(el.dataset.y);
      el.style.top = pyNow(base + shift);
    });
    document.querySelectorAll(".voice").forEach((btn) => {
      const y = Number(btn.dataset.ch) + 1;
      const top = matrixBox.y + (16 - y + 0.5) * (matrixBox.h / 16);
      btn.style.top = pyNow(top);
    });
  }
  if (!midiAssign.hidden) layoutMidiAssign();
  syncBuildVersion(wide);
  const cur = device.cursor();
  crosshair.classList.toggle("on", assistEnabled && cur.on && !window.matchMedia("(prefers-reduced-motion: reduce)").matches);
  if (cur.on) {
    const rect = canvas.getBoundingClientRect();
    const cx = rect.left + ((cur.x - 0.5) / cols) * rect.width;
    const cy = rect.top + ((16 - cur.y + 0.5) / 16) * rect.height;
    document.documentElement.style.setProperty("--cx", `${cx}px`);
    document.documentElement.style.setProperty("--cy", `${cy}px`);
  }
  requestAnimationFrame(markVoice);
}

device.start();
function pauseIfInactive() {
  device.releaseInputs();
  document.querySelectorAll(".pad.on").forEach(p => p.classList.remove("on"));
  if (device.playing()) device.pause();
}
document.addEventListener("visibilitychange", () => {
  if (document.hidden) pauseIfInactive();
});
window.addEventListener("pagehide", pauseIfInactive);
window.addEventListener("blur", pauseIfInactive);
setDeviceFocused(true);
canvas.focus({ preventScroll: true });
markVoice();

const WELCOME_KEY = "toern-web-welcome-hide";
const welcomeModal = document.querySelector("#welcome-modal");
const welcomeDismiss = document.querySelector("#welcome-dismiss");
const welcomeHide = document.querySelector("#welcome-hide");
let welcomePrevFocus = null;

function openWelcome() {
  welcomePrevFocus = document.activeElement;
  welcomeModal.hidden = false;
  welcomeDismiss?.focus();
}

function closeWelcome() {
  if (welcomeHide?.checked) localStorage.setItem(WELCOME_KEY, "1");
  welcomeModal.hidden = true;
  (welcomePrevFocus || canvas)?.focus?.({ preventScroll: true });
}

welcomeDismiss?.addEventListener("click", closeWelcome);
welcomeModal?.addEventListener("click", (e) => {
  if (e.target === welcomeModal) closeWelcome();
});
window.addEventListener("keydown", (e) => {
  if (e.key === "Escape" && welcomeModal && !welcomeModal.hidden) {
    e.preventDefault();
    e.stopPropagation();
    closeWelcome();
  }
}, true);

const ENTRY_KEY = "toern-web-entry";
const entryGate = document.querySelector("#entry-gate");
const rotateGate = document.querySelector("#rotate-gate");
let welcomeAfterRotate = false;

function isHandheld() {
  const ua = navigator.userAgent || "";
  const ipad = /iPad/.test(ua) || (navigator.platform === "MacIntel" && navigator.maxTouchPoints > 1);
  return ipad || /iPhone|iPod|Android|webOS|BlackBerry|IEMobile|Opera Mini/i.test(ua);
}

function isLandscape() {
  return window.innerWidth >= window.innerHeight;
}

function hashParts() {
  return (location.hash || "").replace(/^#/, "").split(/[&/]/).filter(Boolean);
}

function hashWithoutMobile() {
  return hashParts().filter((part) => part.split("=")[0].trim().toLowerCase() !== "mobile").join("&");
}

function hashWithMobile() {
  const rest = hashWithoutMobile();
  return rest ? `${rest}&mobile` : "mobile";
}

function maybeOpenWelcome() {
  if (!welcomeModal || welcomeModal.hidden === false) return;
  if (localStorage.getItem(WELCOME_KEY) === "1") return;
  if (rotateGate && !rotateGate.hidden) return;
  if (entryGate && !entryGate.hidden) return;
  openWelcome();
}

function syncRotateGate() {
  const show = document.documentElement.classList.contains("mobile-ui")
    && entryGate?.hidden !== false
    && !isLandscape();
  if (rotateGate) rotateGate.hidden = !show;
  document.documentElement.classList.toggle("rotate-gate-on", show);
  if (!show && welcomeAfterRotate) {
    welcomeAfterRotate = false;
    maybeOpenWelcome();
  }
}

function finishMobileChoice() {
  if (!isLandscape()) {
    welcomeAfterRotate = localStorage.getItem(WELCOME_KEY) !== "1";
    syncRotateGate();
    return;
  }
  syncRotateGate();
  maybeOpenWelcome();
}

document.querySelector("#entry-yes")?.addEventListener("click", () => {
  sessionStorage.setItem(ENTRY_KEY, "yes");
  entryGate.hidden = true;
  document.documentElement.classList.remove("entry-gate-on");
  const next = hashWithMobile();
  if ((location.hash || "").replace(/^#/, "") !== next) location.hash = next;
  setMobileUi(true).then(() => {
    markVoice();
    finishMobileChoice();
  });
});

document.querySelector("#entry-no")?.addEventListener("click", () => {
  sessionStorage.setItem(ENTRY_KEY, "no");
  entryGate.hidden = true;
  document.documentElement.classList.remove("entry-gate-on");
  const next = hashWithoutMobile();
  if ((location.hash || "").replace(/^#/, "") !== next) location.hash = next;
  else setMobileUi(false).then(() => markVoice());
  maybeOpenWelcome();
});

window.addEventListener("resize", syncRotateGate);
window.addEventListener("orientationchange", syncRotateGate);

if (isHandheld() && !sessionStorage.getItem(ENTRY_KEY)) {
  entryGate.hidden = false;
  document.documentElement.classList.add("entry-gate-on");
  document.querySelector("#entry-yes")?.focus();
} else if (document.documentElement.classList.contains("mobile-ui") && !isLandscape()) {
  welcomeAfterRotate = localStorage.getItem(WELCOME_KEY) !== "1";
  syncRotateGate();
} else {
  document.documentElement.classList.remove("entry-gate-on");
  maybeOpenWelcome();
}
