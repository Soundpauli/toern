const TEENSY_VENDOR_ID = 0x16c0;

export async function permittedTeensyPort(serial) {
  const ports = await serial?.getPorts?.() ?? [];
  return ports.find(port =>
    port.connected !== false && port.getInfo().usbVendorId === TEENSY_VENDOR_ID
  ) ?? null;
}

export async function chooseTeensyPort(serial, onPermissionNeeded) {
  if (!serial) throw new Error('Use Chrome or Edge on a desktop computer to connect over USB.');
  const port = await permittedTeensyPort(serial);
  if (port) return port;

  onPermissionNeeded?.();
  return serial.requestPort({ filters: [{ usbVendorId: TEENSY_VENDOR_ID }] });
}

// Opening at 134 baud is the Teensy reboot request. Register first because
// the serial interface can disappear before open() resolves.
export async function rebootTeensyPort(port) {
  let onDisconnect;
  const disconnected = new Promise(resolve => {
    onDisconnect = () => resolve(true);
    port.addEventListener('disconnect', onDisconnect, { once: true });
  });
  let timer;
  try {
    await port.open({ baudRate: 134 });
    const timeout = new Promise(resolve => { timer = setTimeout(() => resolve(false), 4000); });
    if (port.connected === false) return true;
    return await Promise.race([disconnected, timeout]);
  } finally {
    clearTimeout(timer);
    port.removeEventListener('disconnect', onDisconnect);
    try { await port.close(); } catch {}
  }
}
