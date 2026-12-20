import { mountFirmwareWizard } from './firmware-wizard.js';
import './firmware-wizard.css';
import { mountSetupWizard } from './setup-wizard.js';
import {
  FirmwareFile,
  TeensyFlasher,
  SerialPortManager,
  TEENSY_DEVICE_FILTERS
} from './Teensy-Loader.js';
import { chooseTeensyPort, permittedTeensyPort, rebootTeensyPort } from './teensy-serial.js';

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
    (document.getElementById('installStep').hidden ? document.getElementById('firmwareChannels') : document.getElementById('uploadFirmwareBtn')).scrollIntoView({ behavior: 'smooth', block: 'center' });
    setStatus('Install the current firmware (MODULR for an external-touch panel), then reconnect in guided setup. Your answers are kept.');
  },
});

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
const flashProgress = document.getElementById('flashProgress');
const deviceHelp = document.getElementById('deviceHelp');
uploadBtn.disabled = true;
const firmwareWizard = mountFirmwareWizard(document.getElementById('firmwareWizard'), {
  onInvalidate() {
    ++firmwareLoadRequest;
    firmwareData = null;
    firmwareName = null;
    uploadBtn.disabled = true;
    setStatus('');
    flashProgress.hidden = true;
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

    uploadBtn.disabled = false;
  },
});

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

const usbStatus = document.getElementById('usbStatus');
let detectionRequest = 0;
async function showDetectedDevice() {
  const request = ++detectionRequest;
  try {
    const [port, bootloader] = await Promise.all([
      permittedTeensyPort(navigator.serial),
      permittedBootloader(),
    ]);
    if (request !== detectionRequest) return;
    usbStatus.textContent = bootloader ? 'Teensy bootloader detected.' : port ? 'Teensy detected over USB.' : '';
    usbStatus.hidden = !usbStatus.textContent;
  } catch {
    if (request === detectionRequest) usbStatus.hidden = true;
  }
}
for (const usb of [navigator.serial, navigator.hid]) {
  usb?.addEventListener('connect', showDetectedDevice);
  usb?.addEventListener('disconnect', showDetectedDevice);
}
void showDetectedDevice();

let awaitingHid = false;
const selectBtn = document.getElementById('selectDeviceBtn');

function showHidChoice(message) {
  awaitingHid = true;
  deviceHelp.open = true;
  setStatus(message);
}

async function rebootIntoBootloader() {
  if (serialManager.serialPort) {
    try { await serialManager.closeSerialPort(); } catch (_) {}
  }
  const port = await chooseTeensyPort(navigator.serial, () => {
    setStatus('Allow USB access to the Teensy in the browser dialog.');
  });
  if (port.readable || port.writable) {
    try { await port.close(); } catch (_) {}
  }
  setStatus('Getting your TŒRN ready. Keep it plugged in…');
  if (!await rebootTeensyPort(port)) {
    throw new Error('The Teensy stayed on its serial port. Close any other serial program and click Update my TŒRN again.');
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
  if (already) {
    awaitingHid = false;
    return already;
  }
  if (!navigator.serial || (awaitingHid && !await permittedTeensyPort(navigator.serial))) return null;

  await rebootIntoBootloader();
  const appeared = await waitForPermittedBootloader(2500);
  if (appeared) {
    awaitingHid = false;
    return appeared;
  }
  return null;
}

selectBtn.addEventListener('click', async () => {
  if (!navigator.hid) { setStatus('Use Chrome or Edge on a desktop computer.'); return; }
  if (setupWizard.busy || uploadBtn.disabled) { setStatus('Finish or stop the current device operation first.'); return; }
  try {
    const device = await permittedBootloader() ??
      (await navigator.hid.requestDevice({ filters: TEENSY_DEVICE_FILTERS }))[0];
    if (device) {
      awaitingHid = false;
      deviceHelp.open = false;
      void showDetectedDevice();
      setStatus(`Teensy ready: ${device.productName || 'bootloader'}. Press ${uploadBtn.textContent}.`);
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
  if (!navigator.hid) {
    setStatus('Use Chrome or Edge on a desktop computer.');
    return;
  }

  flashProgress.hidden = true;
  uploadBtn.disabled = true;
  firmwareWizard.setFlashing(true);
  setupWizard.setFlashing(true);
  try {
    await setupWizard.disconnect();
    const device = await ensureBootloader();
    if (!device) {
      showHidChoice('If the red light is on, click Choose Teensy bootloader to allow access. Otherwise, press the programming button first.');
      return;
    }

    deviceHelp.open = false;
    const fw = new FirmwareFile(firmwareData, firmwareName, device.productId);
    const blocks = await fw.buildBlocks();

    flashProgress.value = 0;
    flashProgress.hidden = false;
    setStatus('Updating your TŒRN. Keep the USB cable plugged in.');

    await flasher.flashFirmware(blocks, device, (progress) => {
      flashProgress.value = progress;
    });

    setStatus('Update complete! Your TŒRN will restart. Once it lights up again, you’re ready to play.');
    setupWizard.afterFlash();
  } catch (err) {
    const blocked = err && (err.name === 'SecurityError' || err.name === 'NotAllowedError' || err.name === 'NotFoundError');
    deviceHelp.open = true;
    setStatus(blocked
      ? 'No device connected. Try Update my TŒRN again, or use the connection help below.'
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
