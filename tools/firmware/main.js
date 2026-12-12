import { mountFirmwareWizard } from './firmware-wizard.js';
import './firmware-wizard.css';
import { mountSetupWizard } from './setup-wizard.js';
import {
  FirmwareFile,
  TeensyFlasher,
  SerialPortManager,
  TEENSY_DEVICE_FILTERS
} from './Teensy-Loader.js';

let selectedDevice = null;
let firmwareData = null;
let firmwareName = null;
let firmwareLoadRequest = 0;

const flasher = new TeensyFlasher();
const serialManager = new SerialPortManager();
const setupWizard = mountSetupWizard(document.getElementById('setupWizard'), {
  beforeConnect: async () => {
    if (serialManager.serialPort) await serialManager.closeSerialPort();
  },
  installFirmware: () => {
    document.getElementById('uploadFirmwareBtn').scrollIntoView({ behavior: 'smooth', block: 'center' });
    setStatus('Install the current firmware (MODULR for an external-touch panel), then reconnect in guided setup. Your answers are kept.');
  },
});

/**
 * Helper to update both a status box in the UI and the console.
 * If message is empty or null, hides the status box.
 * @param {string} message
 */
function setLoaded(message) {
  document.getElementById('firmwareLoaded').textContent = message || '';
}

function setStatus(message) {
  const statusElem = document.getElementById('status');
  if (!message) {
    statusElem.style.display = 'none';
    statusElem.textContent = '';
    return;
  }
  console.log(message);
  statusElem.style.display = 'block';
  statusElem.textContent = message;
}

serialManager.onData = (line) => {
  const logArea = document.getElementById('log');
  logArea.value += (logArea.value ? '\n' : '') + line;
  logArea.scrollTop = logArea.scrollHeight;
};

const uploadBtn = document.getElementById('uploadFirmwareBtn');
uploadBtn.disabled = true;
const firmwareWizard = mountFirmwareWizard(document.getElementById('firmwareWizard'), {
  onInvalidate() {
    ++firmwareLoadRequest;
    firmwareData = null;
    firmwareName = null;
    uploadBtn.disabled = true;
    setLoaded('');
  },
  onBusy(busy) { uploadBtn.disabled = busy || !firmwareData; },
  async onReady(job, url) {
    const request = ++firmwareLoadRequest;
    const res = await fetch(url);
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    const buf = await res.arrayBuffer();
    const digest = Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', buf)), b => b.toString(16).padStart(2,'0')).join('');
    if (digest !== job.sha256) throw new Error('Firmware checksum mismatch');
    if (request !== firmwareLoadRequest) return;
    firmwareData = new Uint8Array(buf);
    firmwareName = `toern-${job.config.channel}-${job.config.hardware}-${job.id.slice(0,12)}.hex`;
    setLoaded(`${job.release.label} ${job.release.version} · ${job.config.hardware} · ${job.id.slice(0,12)}`);
    uploadBtn.disabled = false;
  },
});

// Running TŒRN sketch is USB serial (vendor 0x16C0). Bootloader PIDs are TEENSY_DEVICE_FILTERS.
// Opening that port at 134 baud is the Teensy reboot-to-bootloader request.
const REBOOT_BAUD = 134;

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

async function permittedBootloader() {
  if (!navigator.hid?.getDevices) return null;
  const devices = await navigator.hid.getDevices();
  return devices.find((device) => TEENSY_DEVICE_FILTERS.some(
    (filter) => filter.vendorId === device.vendorId && filter.productId === device.productId
  )) || null;
}

let awaitingHid = false;
const selectBtn = document.getElementById('selectDeviceBtn');

function showHidChoice(message) {
  awaitingHid = true;
  selectBtn.hidden = false;
  setStatus(message);
}

async function chooseRunningPort() {
  // Always ask. A stored port can be a stale bootloader session, and the HID
  // list cannot see a sketch that is still running.
  setStatus('Choose the running Teensy serial port.');
  return navigator.serial.requestPort({ filters: [{ usbVendorId: 0x16c0 }] });
}

function waitForDisconnect(port, ms) {
  return new Promise((resolve) => {
    const timer = setTimeout(() => {
      port.removeEventListener('disconnect', onGone);
      resolve(false);
    }, ms);
    const onGone = () => {
      clearTimeout(timer);
      resolve(true);
    };
    port.addEventListener('disconnect', onGone, { once: true });
  });
}

async function rebootIntoBootloader() {
  if (serialManager.serialPort) {
    try { await serialManager.closeSerialPort(); } catch (_) {}
  }
  const port = await chooseRunningPort();
  if (port.readable || port.writable) {
    try { await port.close(); } catch (_) {}
  }
  setStatus('Rebooting into programming mode…');
  await port.open({ baudRate: REBOOT_BAUD });
  const gone = await waitForDisconnect(port, 4000);
  try { await port.close(); } catch (_) {}
  if (!gone) {
    throw new Error('The Teensy stayed on its serial port. Close any other serial program and try Upload again.');
  }
  await sleep(800);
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

// Serial open at 134 baud reboots a running sketch. The HID bootloader exists
// only after that serial port disconnects and the red LED is on.
async function ensureBootloader() {
  const already = await permittedBootloader();
  if (already) return already;
  if (awaitingHid) return null;

  await rebootIntoBootloader();
  const appeared = await waitForPermittedBootloader(2500);
  if (appeared) {
    awaitingHid = false;
    selectBtn.hidden = false;
    return appeared;
  }
  showHidChoice('Teensy is in programming mode. Click Choose Teensy bootloader.');
  return null;
}

selectBtn.addEventListener('click', async () => {
  if (!navigator.hid) { setStatus('Use Chrome or Edge on a desktop computer.'); return; }
  if (setupWizard.busy || uploadBtn.disabled) { setStatus('Finish or stop the current device operation first.'); return; }
  try {
    const devices = await navigator.hid.requestDevice({ filters: TEENSY_DEVICE_FILTERS });
    if (devices && devices.length > 0) {
      selectedDevice = devices[0];
      awaitingHid = false;
      selectBtn.hidden = false;
      setStatus(`Teensy ready: ${selectedDevice.productName || 'bootloader'}. Press ${uploadBtn.textContent}.`);
    } else {
      setStatus('No device selected. Press the Teensy programming button so its red LED is on.');
    }
  } catch (error) {
    setStatus(`Device selection error: ${error}`);
    console.error('Device selection error:', error);
  }
});

document.getElementById('uploadFirmwareBtn').addEventListener('click', async () => {
  if (setupWizard.busy || firmwareWizard.busy) { setStatus('Finish firmware selection or the current device setup before flashing.'); return; }
  if (!firmwareData) {
    setStatus('Firmware is still loading.');
    return;
  }
  if (!navigator.hid || (!selectedDevice && !navigator.serial)) {
    setStatus('Use Chrome or Edge on a desktop computer.');
    return;
  }

  uploadBtn.disabled = true;
  firmwareWizard.setFlashing(true);
  setupWizard.setFlashing(true);
  try {
    await setupWizard.disconnect();
    const device = selectedDevice || await ensureBootloader();
    if (!device) {
      showHidChoice('Teensy is in programming mode. Click Choose Teensy bootloader, then Upload Firmware.');
      return;
    }
    selectedDevice = null;

    const fw = new FirmwareFile(firmwareData, firmwareName, device.productId);
    const blocks = await fw.buildBlocks();

    document.getElementById('flashProgress').value = 0;
    setStatus('Flashing firmware...');

    await flasher.flashFirmware(blocks, device, (progress) => {
      document.getElementById('flashProgress').value = progress;
    });

    setStatus('Flash complete! You can now configure your device in guided setup below.');
    setupWizard.afterFlash();
  } catch (err) {
    selectedDevice = null;
    const blocked = err && (err.name === 'SecurityError' || err.name === 'NotAllowedError' || err.name === 'NotFoundError');
    setStatus(blocked
      ? 'Factory firmware or no serial port? Press the Teensy programming button, then Choose Teensy bootloader and upload.'
      : `Flashing error: ${err}`);
    console.error('Flashing error:', err);
  } finally {
    uploadBtn.disabled = !firmwareData;
    firmwareWizard.setFlashing(false);
    setupWizard.setFlashing(false);
  }
});

document.getElementById('openSerialBtn').addEventListener('click', async () => {
  if (setupWizard.busy || uploadBtn.disabled) { setStatus('Wait for the current device operation to finish.'); return; }
  try {
    await setupWizard.disconnect();
    await serialManager.openSerialPort({ baudRate: 115200 });
    setStatus('Serial opened.');
  } catch (err) {
    setStatus(`Serial open error: ${err}`);
    console.error('Serial open error:', err);
  }
});

document.getElementById('closeSerialBtn').addEventListener('click', async () => {
  try {
    await serialManager.closeSerialPort();
    setStatus('Serial closed.');
  } catch (err) {
    setStatus(`Serial close error: ${err}`);
    console.error('Serial close error:', err);
  }
});
