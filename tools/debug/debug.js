import {
  FirmwareFile,
  TeensyFlasher,
  TEENSY_DEVICE_FILTERS,
} from './Teensy-Loader.js';
import { chooseTeensyPort, permittedTeensyPort, rebootTeensyPort } from './teensy-serial.js';

const HEX = {
  capacitive: { debug: 'hex/toern_debug_capacitive.hex?v=312a', before: 'hex/toern_before_capacitive.hex?v=312a' },
  modulr: { debug: 'hex/toern_debug_modulr.hex?v=312a', before: 'hex/toern_before_modulr.hex?v=312a' },
};

const state = {
  panel: null,
  image: 'debug',
  step: 1,
  port: null,
  reader: null,
  writer: null,
  buffer: '',
  pending: null,
  latest: null,
  identity: null,
  samples: [],
  clockTimes: {},
  poll: null,
  polling: false,
  receipt: null,
  usbRttMs: null,
  lastSampleAt: 0,
  seen: emptySeen(),
};

const statusEl = document.getElementById('status');
const connectStatusEl = document.getElementById('connectStatus');
const flashStatusEl = document.getElementById('flashStatus');
let connecting = false;
const bootFilters = TEENSY_DEVICE_FILTERS.filter(({ productId }) => productId === 0x0478 || productId === 0x0479);
const flasher = new TeensyFlasher();
let bootloaderMode = null;
let flashing = false;

function emptySeen() {
  return {
    touch: [false, false, false, false, false],
    encoderTurn: [false, false, false, false],
    encoderPress: [false, false, false, false],
    fader: [false, false, false, false],
    pause: false,
    clockIn: false,
  };
}

function sleep(ms) { return new Promise(resolve => setTimeout(resolve, ms)); }

async function permittedBootloader() {
  if (!navigator.hid?.getDevices) return null;
  const devices = await navigator.hid.getDevices();
  return devices.find(device => bootFilters.some(filter => filter.vendorId === device.vendorId && filter.productId === device.productId)) || null;
}

async function waitForPermittedBootloader(ms) {
  const start = performance.now();
  while (performance.now() - start < ms) {
    const device = await permittedBootloader();
    if (device) return device;
    await sleep(200);
  }
  return null;
}

async function rebootIntoBootloader(port) {
  await disconnect();
  if (port.readable || port.writable) {
    try { await port.close(); } catch {}
  }
  setStatus('Getting the instrument ready. Keep it plugged in.');
  if (!await rebootTeensyPort(port)) {
    throw new Error('The Teensy stayed on its serial port. Close other TŒRN tabs and click Flash again.');
  }
}

// Same handoff as firmware.toern.live: reboot a running sketch, then open the
// HalfKay bootloader. A fresh click is required if the browser USB prompt needs
// another user gesture after the reboot.
async function ensureBootloader() {
  const already = await permittedBootloader();
  if (already) return already;

  const serial = navigator.serial;
  const runningPort = await permittedTeensyPort(serial);
  if (runningPort || (serial && !bootloaderMode)) {
    let port;
    try {
      port = runningPort ?? await chooseTeensyPort(serial, () => {
        setStatus('Select Teensy in the browser dialog.');
      });
    } catch (error) {
      if (error.name !== 'NotFoundError') throw error;
      bootloaderMode = 'manual';
      setStatus('If the red light is off, press the programming button on the Teensy. Then click Flash again.');
      return null;
    }
    await rebootIntoBootloader(port);
    bootloaderMode = 'rebooted';
    const bootloader = await waitForPermittedBootloader(2500);
    if (bootloader) return bootloader;
  }

  if (navigator.userActivation?.isActive === false) {
    setStatus('The instrument is in programming mode. Click Flash again, then choose Teensy.');
    return null;
  }

  setStatus('Select Teensy or “Unknown device” in the browser dialog.');
  const [device] = await navigator.hid.requestDevice({ filters: bootFilters });
  if (!device) setStatus('Make sure the red light is on, then click Flash again.');
  return device || null;
}

function setStatus(text) {
  statusEl.textContent = text;
  if (connectStatusEl) connectStatusEl.textContent = text;
  if (flashStatusEl) flashStatusEl.textContent = text;
}
function expectedExttouch() { return state.panel === 'modulr' ? 1 : 0; }
function expectedHz() { return state.panel === 'modulr' ? 25000 : 100000; }

function showStep(step) {
  state.step = step;
  document.querySelectorAll('[data-step]').forEach(section => {
    section.classList.toggle('hidden', Number(section.dataset.step) !== step);
  });
  document.getElementById('stepProgress').textContent = `Step ${step} of 5`;
  if (step === 5) summarize();
  window.scrollTo(0, 0);
}

function clamp(value, max) {
  const n = Number(value);
  if (!Number.isFinite(n)) return 0;
  return Math.max(0, Math.min(max, n));
}

function noteSeen(sample) {
  if (!sample) return;
  (sample.touch || []).forEach((pad, i) => {
    if (pad?.value || pad?.count) state.seen.touch[i] = true;
  });
  (sample.encoder || []).forEach((enc, i) => {
    if ((enc?.moves || 0) > 0) state.seen.encoderTurn[i] = true;
    if (enc?.press || (enc?.presses || 0) > 0) state.seen.encoderPress[i] = true;
  });
  (sample.fader || []).forEach((fader, i) => {
    if (state.panel === 'modulr' && fader?.used && Number(fader.raw) !== 65535 && (fader.ok || 0) > 1) {
      const previous = state.samples.length > 1 ? state.samples[state.samples.length - 2]?.fader?.[i] : null;
      if (previous && previous.raw !== fader.raw) state.seen.fader[i] = true;
    }
  });
  if ((sample.pause?.calls || 0) > 0) state.seen.pause = true;
  if ((sample.clock_io?.in_analog || sample.analog?.pulses || sample.clock_io?.in_midi || 0) > 0) state.seen.clockIn = true;
}

// Keep the panel mounted. Each serial reply only changes values and indicators.
const byId = id => document.getElementById(id);
function reading(parent, label, kind = '') {
  const cell = document.createElement('div');
  cell.className = 'reading ' + kind;
  cell.innerHTML = '<span></span><strong></strong><small></small>';
  const [name, value, detail] = cell.children;
  name.textContent = label;
  parent.append(cell);
  return (number, hint, status = '', fraction = 0) => {
    if (value.textContent !== String(number)) value.textContent = number;
    if (detail.textContent !== hint) detail.textContent = hint;
    if (cell.dataset.status !== status) cell.dataset.status = status;
    if (kind === 'slider') cell.style.setProperty('--pos', clamp(fraction, 1) * 100 + '%');
  };
}

const bank = (id, label, count, kind) => Array.from({ length: count }, (_, i) =>
  reading(byId(id), label + ' ' + (i + 1), kind));
const pads = bank('touchBoard', 'Touch', 5, 'switch');
const knobs = bank('knobBoard', 'Knob', 4, 'switch');
const turns = bank('encoderBoard', 'Encoder', 4, 'dial');
const sliders = bank('faderBoard', 'Fader', 4, 'slider');
const signals = ['Analog in', 'MIDI in', 'Analog out', 'MIDI out'].map(label => reading(byId('clockGrid'), label, 'signal'));
const health = ['MIDI overruns', 'PPQN drops', 'I²C errors', 'Loop stalls', 'MIDI queue', 'Loop peak', 'Steps', 'Pauses', 'Missed edges', 'I²C skips', 'Beat', 'FN']
  .map(label => reading(byId('healthGrid'), label));
const ms = us => us == null ? '—' : (us / 1000).toFixed(us < 100000 ? 2 : 1) + ' ms';

function renderControls(sample) {
  const modular = state.panel === 'modulr';
  byId('faderBoard').hidden = !modular;
  pads.forEach((show, i) => {
    const pad = sample.touch?.[i];
    const button = modular ? ['A', 'B', 'C', null, 'D · FN'][i] : '';
    if (button === null || !pad) return show('—', 'Not fitted', 'off');
    const label = button ? button + ' · ' : i === 4 ? 'FN · ' : '';
    show(pad.value ? '1' : '0', label + pad.count + ' taps', pad.value ? 'held' : pad.count ? 'seen' : '');
  });
  knobs.forEach((show, i) => {
    const e = sample.encoder?.[i];
    if (!e) return;
    show(e.press ? '1 · Down' : '0 · Up', e.presses + ' presses', e.press ? 'held' : e.presses ? 'seen' : '');
    turns[i](e.turn, e.moves + ' changes', e.moves ? 'seen' : '');
  });
  if (modular) sliders.forEach((show, i) => {
    const f = sample.fader?.[i];
    if (!f || !(sample.fader_mask & (1 << i))) return show('—', 'Not detected', 'off');
    if (!f.ok) return show('—', 'Waiting for ADC');
    show(f.pos, 'of 1023 · ' + f.age_ms + ' ms ago', f.age_ms > 80 ? 'warn' : state.seen.fader[i] ? 'seen' : '', f.pos / 1023);
  });
}

function renderClock(sample) {
  const io = sample.clock_io || {};
  const mode = sample.clock_mode === 1 ? 'Internal' : sample.analog_ext ? 'Analog slave · ' + sample.ppqn + ' PPQN' : 'MIDI slave';
  byId('clockMeta').textContent = mode + ' · ' + (sample.bpm ?? '—') + ' BPM · ' + (sample.playing ? 'Playing' : 'Stopped');
  const now = performance.now();
  ['in_analog', 'in_midi', 'out_analog', 'out_midi'].forEach((key, i) => {
    const count = io[key];
    if (!count) return signals[i]('Idle', 'No pulses seen');
    // An unchanged counter must stay idle across a wrap of micros().
    if (state.clockTimes[key]?.count !== count) {
      state.clockTimes[key] = { count, at: now - io[key + '_age_us'] / 1000 };
    }
    const age = now - state.clockTimes[key].at;
    const recent = age < 2000;
    const last = recent ? ms(io[key + '_age_us']) : Math.floor(age / 1000) + ' s';
    signals[i](count + (count === 1 ? ' pulse' : ' pulses'),
      'Interval ' + (count > 1 ? ms(io[key + '_period_us']) : '—') + ' · Age ' + last, recent ? 'seen' : '');
  });
  const loop = sample.loop || {};
  [io.rx_overruns, sample.analog?.queue_drops, sample.i2c?.errors, loop.stalls].forEach((value, i) =>
    health[i](value ?? '—', ['Bytes lost', 'Pulses lost', 'Bus faults', 'Over 50 ms'][i], value ? 'warn' : ''));
  health[4](ms(io.max_queue_age_us), 'Longest wait');
  health[5](ms(loop.max_us), 'Longest loop');
  health[6](sample.analog?.steps ?? '—', 'Analog clock');
  health[7](sample.pause?.calls ?? '—', 'Knob 3: ' + (sample.pause?.enc3_press_ms ?? 0) + ' ms');
  health[8](sample.analog?.missed_edges ?? '—', 'Analog clock', sample.analog?.missed_edges ? 'warn' : '');
  health[9](sample.i2c?.skipped ?? '—', 'Bus transfers', sample.i2c?.skipped ? 'warn' : '');
  health[10](sample.beat ?? '—', sample.mode || 'Mode');
  health[11](sample.fn_held ? 'Held' : 'Up', sample.exttouch ? 'Button D' : 'Touch 5', sample.fn_held ? 'held' : '');
  const stage = String(loop.last_stall_stage || '').replaceAll('_', ' ');
  const detail = byId('stallDetail');
  detail.textContent = loop.stalls ? 'Last stall: ' + stage + ' · ' + ms(loop.last_stall_us) : 'No loop stalls recorded';
  detail.classList.toggle('warn', Boolean(loop.stalls));
}

function renderLive(sample) {
  if (!sample) return;
  state.lastSampleAt = Date.now();
  noteSeen(sample);
  byId('liveMeta').textContent = sample.firmware + ' · ' + (sample.exttouch ? 'Modulr' : 'Capacitive') +
    (state.usbRttMs == null ? '' : ' · USB ' + state.usbRttMs + ' ms');
  renderControls(sample);
  renderClock(sample);
}

function summarize() {
  const working = [];
  const failing = [];
  const sample = state.latest;
  const touchNames = state.panel === 'modulr'
    ? ['Button A', 'Button B', 'Button C', 'Touch 4', 'Button D']
    : ['Touch 1', 'Touch 2', 'Touch 3', 'Touch 4', 'Touch 5'];
  if (state.image !== 'before') {
    state.seen.touch.forEach((seen, i) => {
      if (state.panel === 'modulr' && i === 3) return;
      (seen ? working : failing).push(seen ? `${touchNames[i]} moved` : `${touchNames[i]} was not seen`);
    });
    state.seen.encoderTurn.forEach((seen, i) => {
      (seen ? working : failing).push(seen ? `Encoder ${i + 1} turned` : `Encoder ${i + 1} turn was not seen`);
    });
    state.seen.encoderPress.forEach((seen, i) => {
      (seen ? working : failing).push(seen ? `Encoder ${i + 1} pressed` : `Encoder ${i + 1} press was not seen`);
    });
    if (state.panel === 'modulr') {
      state.seen.fader.forEach((seen, i) => {
        const present = sample ? Boolean(sample.fader_mask & (1 << i)) : true;
        if (!present) return;
        (seen ? working : failing).push(seen ? `Fader ${i + 1} moved` : `Fader ${i + 1} was not seen moving`);
      });
    }
  }
  if (sample?.schema === 'toern-field-debug/1') {
    if ((sample.loop?.stalls || 0) > 0) {
      failing.push(`Loop stalls: ${sample.loop.stalls}, last ${sample.loop.last_stall_stage} (${sample.loop.last_stall_us} µs)`);
    } else working.push('No loop stall recorded');
    if (sample.clock_io?.rx_overruns) failing.push('MIDI RX overruns: ' + sample.clock_io.rx_overruns);
    if (sample.analog?.queue_drops) failing.push('PPQN queue drops: ' + sample.analog.queue_drops);
    if ((sample.i2c?.skipped || 0) > 0) failing.push(`I2C skipped transactions: ${sample.i2c.skipped}`);
    else working.push('No I2C skips recorded');
    const pulses = sample.analog?.pulses || 0;
    const steps = sample.analog?.steps || 0;
    if (sample.analog_ext && sample.playing && pulses > 0 && steps === 0) failing.push('Clock pulses arrived but no steps were counted');
    // Incoming pulses also count while stopped, so lifetime totals have no fixed ratio.
    else if (sample.analog_ext && steps > 0) working.push('Analog clock advanced the sequencer');
    if (state.seen.pause) working.push('Pause was counted by the instrument');
    if (sample.fn_held) failing.push('FN looked held during the session');
    if (state.panel === 'modulr') {
      const stale = (sample.fader || []).some((f, i) => (sample.fader_mask & (1 << i)) && (!f.ok || f.age_ms > 80));
      if (!sample.fader_mask) failing.push('No faders detected');
      else if (stale) failing.push('A fader is waiting for data or older than 80 ms');
      else working.push('Fader samples are fresh');
    }
  } else if (state.image === 'before') {
    working.push('Earlier firmware has no live counters');
  }
  document.getElementById('workingList').innerHTML = working.map(x => `<li>${x}</li>`).join('') || '<li>None yet</li>';
  document.getElementById('failingList').innerHTML = failing.map(x => `<li>${x}</li>`).join('') || '<li>None yet</li>';
  return { working, failing };
}

function packageJson() {
  const summary = summarize();
  return {
    schema: 'toern-field-debug/1',
    savedAt: new Date().toISOString(),
    identity: {
      firmware: state.latest?.firmware || state.identity?.firmware || null,
      commit: state.latest?.commit || null,
      exttouch: state.latest?.exttouch ?? state.identity?.exttouch ?? null,
      i2c_hz: state.latest?.i2c_hz ?? state.identity?.i2c_hz ?? null,
      fader_mask: state.latest?.fader_mask ?? state.identity?.fader_mask ?? null,
      clock: state.latest?.analog_ext ? 'SLAVE:PPQN' : state.latest?.clock_mode ?? null,
      settings_crc: state.identity?.settings_crc || null,
      panel: state.panel,
      image: state.image,
      browser: navigator.userAgent,
      usb_rtt_ms: state.usbRttMs,
    },
    summary,
    seen: state.seen,
    samples: state.samples,
    raw: state.latest,
  };
}

function parseConfigLine(line) {
  const text = line.slice(7);
  try {
    return JSON.parse(text);
  } catch (error) {
    // Older debug images can emit an empty bpm value.
    if (!text.includes('"bpm":,')) throw error;
    return JSON.parse(text.replace('"bpm":,', '"bpm":null,'));
  }
}

function handleLine(line) {
  if (line.startsWith('CONFIG ')) {
    try {
      const payload = parseConfigLine(line);
      if (payload.schema === 'toern-field-debug/1') {
        state.latest = payload;
        state.samples.push({ t: Date.now(), usb_rtt_ms: state.usbRttMs, ...payload });
        if (state.samples.length > 320) state.samples.shift();
        renderLive(payload);
      }
      if (state.pending) {
        const pending = state.pending;
        state.pending = null;
        pending.resolve(payload);
      }
    } catch {
      if (state.pending) {
        const pending = state.pending;
        state.pending = null;
        pending.reject(new Error('The instrument sent an unreadable reply.'));
      }
    }
    return;
  }
  if (state.pending && (line.startsWith('OK ') || line.startsWith('ERR '))) {
    const pending = state.pending;
    state.pending = null;
    pending.resolve(line);
  }
}

async function readLoop() {
  const decoder = new TextDecoder();
  const reader = state.reader;
  try {
    while (reader && state.reader === reader) {
      const { value, done } = await reader.read();
      if (done) break;
      state.buffer += decoder.decode(value, { stream: true });
      let end;
      while ((end = state.buffer.indexOf('\n')) >= 0) {
        const line = state.buffer.slice(0, end).trim();
        state.buffer = state.buffer.slice(end + 1);
        if (line) handleLine(line);
      }
    }
  } catch {
    // Closing the port cancels the reader.
  }
}

async function request(command, timeout = 4000) {
  if (!state.writer) throw new Error('Connect first.');
  if (state.pending) throw new Error('Still waiting for the previous reply.');
  const reply = new Promise((resolve, reject) => {
    const timer = setTimeout(() => {
      if (state.pending) state.pending = null;
      reject(new Error('No reply from the instrument.'));
    }, timeout);
    state.pending = { resolve: value => { clearTimeout(timer); resolve(value); }, reject };
  });
  await state.writer.write(new TextEncoder().encode(command + '\n'));
  return reply;
}

function parseI2cStat(line) {
  const fields = {};
  for (const part of String(line).split(/\s+/)) {
    const [key, value] = part.split('=');
    if (key && value !== undefined) fields[key] = Number(value);
  }
  return fields;
}

async function openRunningPort() {
  const port = await chooseTeensyPort(navigator.serial, () => setStatus('Choose Teensy in the browser dialog.'));
  if (port.readable || port.writable) {
    try { await port.close(); } catch {}
  }
  let lastError = null;
  for (let attempt = 0; attempt < 8; attempt++) {
    try {
      await port.open({ baudRate: 115200 });
      return port;
    } catch (error) {
      lastError = error;
      await sleep(400);
    }
  }
  throw lastError || new Error('The Teensy serial port did not open. Wait for the lights, then press Connect again.');
}

async function requestWhenReady(command, timeout = 2500) {
  let lastError = null;
  for (let attempt = 0; attempt < 8; attempt++) {
    try { return await request(command, timeout); }
    catch (error) {
      lastError = error;
      if (!/No reply/.test(error.message)) throw error;
      await sleep(400);
    }
  }
  throw lastError || new Error('No reply from the instrument.');
}

function stopLivePoll() {
  state.polling = false;
  if (state.poll) {
    clearTimeout(state.poll);
    state.poll = null;
  }
}

async function pollLive() {
  if (!state.writer || state.image === 'before') return;
  state.polling = true;
  const started = performance.now();
  try {
    await request('CONFIG PERF', 1500);
    state.usbRttMs = Math.round(performance.now() - started);

  } catch {
    // A missed poll is retried on the next cycle while the port stays open.
  }
  if (state.polling && state.writer) state.poll = setTimeout(pollLive, 15);
}

function startLivePoll() {
  stopLivePoll();
  state.polling = true;
  pollLive();
}

async function connect() {
  if (connecting) return;
  connecting = true;
  try {
    await connectOnce();
  } catch (error) {
    await disconnect();
    throw error;
  } finally {
    connecting = false;
  }
}

async function connectOnce() {
  if (!state.panel) throw new Error('Choose the panel first.');
  if (!navigator.serial) throw new Error('Use Chrome or Edge on a desktop computer.');
  await disconnect();
  state.latest = null;
  byId('controls').hidden = byId('timing').hidden = state.image === 'before';
  byId('liveMeta').textContent = state.image === 'before' ? 'Earlier firmware · no live counters' : 'Waiting for readings';
  state.seen = emptySeen();
  state.samples = [];
  state.clockTimes = {};
  setStatus('Opening the instrument. Keep the USB cable plugged in.');
  const port = await openRunningPort();
  state.port = port;
  state.reader = port.readable.getReader();
  state.writer = port.writable.getWriter();
  state.buffer = '';
  readLoop();
  await sleep(400);
  const settings = await requestWhenReady('CONFIG GET');
  if (!settings?.ok) throw new Error('The instrument did not return its settings identity.');
  state.identity = {
    firmware: settings.firmware,
    settings_crc: settings.crc,
    playing: settings.playing,
  };
  if (state.image === 'before') {
    const stat = parseI2cStat(await requestWhenReady('I2CSTAT'));
    state.identity.exttouch = stat.exttouch;
    state.identity.i2c_hz = stat.hz;
    state.identity.fader_mask = stat.fader_mask;
    if (!String(settings.firmware || '').startsWith('v3.11')) {
      throw new Error('This is not the earlier firmware. Flash the matching earlier image, then connect again.');
    }
    if (Number(stat.exttouch) !== expectedExttouch() || Number(stat.hz) !== expectedHz()) {
      throw new Error('The running firmware does not match the chosen panel. Flash the other earlier image.');
    }
    document.getElementById('disconnectBtn').disabled = false;
    document.getElementById('saveBtn').disabled = false;
    document.getElementById('downloadBtn').disabled = false;
    showStep(4);
    setStatus('Connected to the earlier firmware. This image has no live counters.');
    return;
  }
  const started = performance.now();
  const perf = await requestWhenReady('CONFIG PERF');
  state.usbRttMs = Math.round(performance.now() - started);
  if (!perf?.ok || perf.firmware !== 'v3.12-dbg') {
    throw new Error('This is not the debug firmware. Flash the debug image for the chosen panel, then connect again.');
  }
  if (Number(perf.exttouch) !== expectedExttouch() || Number(perf.i2c_hz) !== expectedHz()) {
    throw new Error('The running firmware does not match the chosen panel. Flash the other debug image.');
  }
  if (state.panel === 'modulr' && perf.fader_mask === undefined) {
    throw new Error('The Modulr debug image did not report a fader mask. Flash the Modulr debug image again.');
  }
  state.latest = perf;
  renderLive(perf);
  document.getElementById('disconnectBtn').disabled = false;
  document.getElementById('saveBtn').disabled = false;
  document.getElementById('downloadBtn').disabled = false;
  startLivePoll();
  showStep(4);
  if (state.panel === 'modulr' && Number(perf.fader_mask) === 0) {
    setStatus('Connected, but no faders were detected. Move the other controls, then continue.');
  } else if (!perf.touch || !perf.encoder) {
    setStatus('Connected to an older debug image. Flash the new debug firmware to see live controls.');
  } else {
    setStatus('Connected. Move the controls and watch the values change.');
  }
}

async function disconnect() {
  stopLivePoll();
  if (state.pending) {
    const pending = state.pending;
    state.pending = null;
    pending.reject(new Error('Disconnected.'));
  }
  const reader = state.reader;
  const writer = state.writer;
  const port = state.port;
  state.reader = null;
  state.writer = null;
  state.port = null;
  state.buffer = '';
  try { await reader?.cancel(); } catch {}
  try { reader?.releaseLock(); } catch {}
  try { writer?.releaseLock(); } catch {}
  try { await port?.close(); } catch {}
  const disconnectBtn = document.getElementById('disconnectBtn');
  if (disconnectBtn) disconnectBtn.disabled = true;
}

async function flash(kind) {
  if (flashing) return;
  if (!state.panel) throw new Error('Choose the panel first.');
  if (!navigator.hid) throw new Error('Use Chrome or Edge on a desktop computer.');
  const url = HEX[state.panel][kind];
  const fileName = url.split('?')[0];
  setStatus('Loading the firmware file.');
  const res = await fetch(url, { cache: 'no-store' });
  if (!res.ok) throw new Error('The firmware file is missing from this page.');
  const data = new Uint8Array(await res.arrayBuffer());
  const blocks = await new FirmwareFile(data, fileName, 0x0478).buildBlocks();
  flashing = true;
  const bar = document.getElementById('flashProgress');
  let writing = false;
  try {
    const device = await ensureBootloader();
    if (!device) return;
    bootloaderMode = null;
    writing = true;
    bar.hidden = false;
    bar.value = 0;
    setStatus('Writing the firmware. Keep the USB cable plugged in.');
    await flasher.flashFirmware(blocks, device, value => { bar.value = value; });
    bar.value = 1;
    state.image = kind;
    setStatus(kind === 'before'
      ? 'Earlier firmware flashed. Wait for the lights, then press Connect.'
      : 'Flash complete. Wait for the lights, then press Connect.');
    showStep(3);
  } catch (error) {
    const blocked = error.name === 'SecurityError' || error.name === 'NotAllowedError' || error.name === 'NotFoundError';
    throw new Error(blocked
      ? 'The browser could not open the Teensy bootloader. Click Flash again and choose Teensy.'
      : error.message);
  } finally {
    flashing = false;
    if (!writing) bar.hidden = true;
  }
}

async function saveOnline() {
  const body = packageJson();
  const res = await fetch('/api/captures', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) });
  if (!res.ok) throw new Error('Online save failed. Download the package instead.');
  const reply = await res.json();
  state.receipt = reply.id;
  document.getElementById('receipt').textContent = `Saved. Receipt code: ${reply.id}`;
  setStatus(`Saved online. Receipt code: ${reply.id}`);
}

function download() {
  const blob = new Blob([JSON.stringify(packageJson(), null, 2)], { type: 'application/json' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = `toern-field-debug-${state.receipt || 'local'}.json`;
  a.click();
}

document.querySelectorAll('.choice').forEach(button => {
  button.addEventListener('click', () => {
    state.panel = button.dataset.panel;
    document.querySelectorAll('.choice').forEach(other => other.setAttribute('aria-pressed', String(other === button)));
    document.getElementById('flashDebugBtn').disabled = false;
    document.getElementById('flashBeforeBtn').disabled = false;
    document.getElementById('nextFromPanel').disabled = false;
    document.getElementById('panelHelp').textContent = state.panel === 'modulr'
      ? 'Modulr uses grounded buttons A–D and four faders. Flash the Modulr debug image.'
      : 'Capacitive pads are Touch 1–5 on the instrument. There are no faders. Flash the capacitive debug image.';
    setStatus('Panel chosen. Flash the debug firmware next.');
  });
});

document.getElementById('nextFromPanel').onclick = () => showStep(2);
document.getElementById('backToPanel').onclick = () => showStep(1);
document.getElementById('nextFromFlash').onclick = () => showStep(3);
document.getElementById('backToFlash').onclick = () => showStep(2);
document.getElementById('backToConnect').onclick = () => showStep(3);
document.getElementById('nextFromLive').onclick = () => showStep(5);
document.getElementById('backToLive').onclick = () => showStep(4);
document.getElementById('flashDebugBtn').onclick = () => flash('debug').catch(error => setStatus(error.message));
document.getElementById('flashBeforeBtn').onclick = () => flash('before').catch(error => setStatus(error.message));
document.getElementById('connectBtn').onclick = () => connect().catch(error => setStatus(error.message));
document.getElementById('disconnectBtn').onclick = () => disconnect().then(() => setStatus('Disconnected.'));
document.getElementById('saveBtn').onclick = () => saveOnline().catch(error => setStatus(error.message));
document.getElementById('downloadBtn').onclick = download;
showStep(1);
