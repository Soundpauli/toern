import test from 'node:test';
import assert from 'node:assert/strict';
import { TeensyFlasher } from '../Teensy-Loader.js';

const mainBlocks = [0x60000000, 0x60001000, 0x60001400].map(address => ({
  address, data: new Uint8Array(1024),
}));
const blocks = { mainBlocks, loaderBlocks: [] };
const reportAddress = report => report[0] | report[1] << 8 | report[2] << 16;

function useSimulatedClock(t) {
  let time = 0;
  t.mock.method(performance, 'now', () => time);
  t.mock.method(globalThis, 'setTimeout', (callback, delay) => {
    time += delay;
    queueMicrotask(callback);
  });
}

test('keeps retrying early block 0x60001400 through transient USB errors', async t => {
  useSimulatedClock(t);
  const written = [];
  let attempts = 0;
  const device = {
    async open() {},
    async sendReport(id, report) {
      const address = reportAddress(report);
      if (address === 0x1400 && ++attempts <= 12) throw new DOMException('Device busy', 'NetworkError');
      written.push(address);
    },
    async close() {},
  };
  await new TeensyFlasher().flashFirmware(blocks, device);
  assert.equal(attempts, 13);
  assert.deepEqual(written, [0, 0x1000, 0x1400, 0xffffff]);
});

test('a disconnect stops retries immediately and skips the restart report', async t => {
  useSimulatedClock(t);
  const hid = new EventTarget();
  t.mock.getter(globalThis, 'navigator', () => ({ hid }));
  const writes = [];
  let closed = false;
  const device = {
    async open() {},
    async sendReport(id, report) {
      const address = reportAddress(report);
      writes.push(address);
      if (address === 0x1400) {
        hid.dispatchEvent(Object.assign(new Event('disconnect'), { device }));
        throw new DOMException('Connection lost', 'NetworkError');
      }
    },
    async close() { closed = true; },
  };
  await assert.rejects(new TeensyFlasher().flashFirmware(blocks, device), /Teensy disconnected at block 0x60001400/);
  assert.deepEqual(writes, [0, 0x1000, 0x1400]);
  assert.equal(closed, true);
});

test('a rejected restart report does not report a successful update', async t => {
  useSimulatedClock(t);
  const device = {
    async open() {},
    async sendReport(id, report) {
      if (reportAddress(report) === 0xffffff) throw new DOMException('Restart rejected', 'NetworkError');
    },
    async close() {},
  };
  await assert.rejects(new TeensyFlasher().flashFirmware(blocks, device), /Could not confirm the restart/);
});
