/** Exercise SDTool's actual connection flow with browser serial ports mocked. */
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

for (const name of ['index.html', 'explorer.html']) {
  const html = readFileSync(new URL(`../../tools/sdtool/${name}`, import.meta.url), 'utf8');
  const slice = (a, b) => html.slice(html.indexOf(a), html.indexOf(b, html.indexOf(a)));
  const teensy = { getInfo: () => ({ usbVendorId: 0x16c0 }) };
  const other = { getInfo: () => ({ usbVendorId: 0x1234 }) };
  let ports = [other, teensy, { getInfo: () => ({ usbVendorId: 0x16c0 }) }];
  let pickerCalls = 0;
  const connections = [], timers = new Map(), listeners = new Map();
  const elements = new Map();
  const state = { connected: false, busy: false };
  const context = vm.createContext({
    state,
    navigator: { serial: {
      getPorts: async () => ports,
      requestPort: async (options) => {
        pickerCalls++;
        assert.equal(options.filters[0].usbVendorId, 0x16c0);
        return teensy;
      },
      addEventListener: (type, cb) => listeners.set(type, cb),
    } },
    $: (id) => {
      if (!elements.has(id)) elements.set(id, {});
      return elements.get(id);
    },
    setTimeout: (cb) => { const id = Symbol(); timers.set(id, cb); return id; },
    clearTimeout: (id) => timers.delete(id),
    dbg() {}, showBanner() {},
    setConnected: (connected) => { state.connected = connected; },
    connectSerial: async (port) => { connections.push(port); state.connected = true; },
  });
  vm.runInContext(
    slice('const TEENSY_FILTERS', 'const state =') +
    slice('let autoConnectPaused', 'async function connectSerial') +
    slice('async function connectFromUi', 'function renderCrumbs'), context);
  const run = (code) => vm.runInContext(code, context);
  // Startup automatically selects a Teensy even among several paired ports.
  const startup = html.slice(html.lastIndexOf('(async () => {'), html.indexOf('</script>', html.lastIndexOf('(async () => {')));
  await run(startup);
  assert.deepEqual(connections, [teensy]);
  assert.equal(pickerCalls, 0);
  // Connected, busy and explicitly disconnected sessions must not reopen USB.
  await run('autoConnect()');
  state.connected = false;
  state.busy = true;
  await run('autoConnect()');
  state.busy = false;
  run('autoConnectPaused = true');
  await run('autoConnect()');
  assert.equal(connections.length, 1);
  // A click resumes automatic selection without a picker.
  await run('connectFromUi()');
  assert.equal(connections.length, 2);
  assert.equal(pickerCalls, 0);
  // No authorized Teensy: silently wait; a click grants permission, filtered to Teensy.
  state.connected = false;
  ports = [other];
  await run('autoConnect()');
  assert.equal(connections.length, 2);
  await run('connectFromUi()');
  assert.equal(pickerCalls, 1);
  // Plugging a Teensy schedules a connection; other serial devices do not.
  timers.clear();
  listeners.get('connect')({ target: other });
  assert.equal(timers.size, 0);
  ports = [other, teensy];
  state.connected = false;
  listeners.get('connect')({ target: teensy });
  assert.equal(timers.size, 1);
  for (const cb of timers.values()) cb();
  await new Promise(setImmediate);
  assert.equal(connections.length, 4);
  assert.equal(pickerCalls, 1);
  // Simultaneous discovery calls open the device only once.
  state.connected = false;
  await Promise.all([run('autoConnect()'), run('autoConnect()')]);
  assert.equal(connections.length, 5);
}
console.log('PASS: both SDTool entry points auto-connect on load/USB arrival, filter devices, avoid duplicate opens, respect Disconnect and request permission only on first-use clicks.');
