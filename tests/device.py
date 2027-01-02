"""Re-use the firmware team's REMOTE panel and CONFIG protocol on one serial lease."""
import json
from pathlib import Path
import threading
import serial
import struct
import sys
import time
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / '_debug/analysis'))
sys.path.insert(0, str(ROOT / 'tools'))
from audio_quality import Panel, ToernRemote, put_pattern, read_line, read_exact
from remote import DeviceRejected
from timing import BPM
from soak import request as config_request


def save_json(path, value):
    tmp = path.with_suffix('.tmp')
    tmp.write_text(json.dumps(value, ensure_ascii=False, indent=2))
    tmp.replace(path)


def load_test_pattern(width):
    # Play two full pages on either layout. Every sixteenth has a marker.
    data = bytearray(bytes((0, 0, 100, 1)) * 4096)
    data.extend(b'\xff\xfe' + struct.pack('<f', BPM) + b'TPIT\x01\x10\x00\x00' + b'\xff' * 4096)
    for step in range(2 * width):
        # Two identical half-bars. Voice 1 anchors the quarters, voice 2 the backbeat.
        position = step % 8
        backing = ((3,), (5, 7), (4, 6), (8,), (3,), (6,), (4, 7), (5, 8))
        voices = {ch: 48 for ch in backing[position]}
        if position in (0, 4):
            voices[1] = 108
        if position == 4:
            voices[2] = 104
        for ch, velocity in voices.items():
            pos = (16 * step + ch) * 4
            data[pos:pos+4] = bytes((ch, velocity, 100, 1))
    return bytes(data)


def pattern(remote):
    # Older audio harness supports fixed-size images only. Keep the TNOT tail.
    with remote.lock:
        usb = remote.serial
        usb.write(b'GETPAT\n')
        header = read_line(usb)
        if not header.startswith('OK '):
            raise RuntimeError(header)
        size = int(header.split()[1])
        if not 20494 <= size <= 20494 + 8 + 512 * 8:
            raise ValueError(f'Unbekannte Patternlänge {size}')
        data = bytearray()
        usb.write(b'ACK\n')
        while len(data) < size:
            data.extend(read_exact(usb, min(512, size-len(data))))
            usb.write(b'ACK\n')
        if read_line(usb) != f'CRC {zlib.crc32(data):08X}':
            raise ValueError('Pattern-CRC fehlerhaft')
        return bytes(data)


def config(remote, cmd):
    with remote.lock:
        return config_request(remote.serial, cmd)


def settings(remote, wanted):
    state = config(remote, 'GET')
    if state['hex'].upper() == wanted.upper():
        return
    for attempt in range(16):
        try:
            config(remote, f'SET {state["crc"]} {wanted.upper()}')
            break
        except ValueError as exc:
            if 'BUSY' not in str(exc) or attempt == 15:
                raise
            time.sleep(.25)
    if config(remote, 'GET')['hex'].lower() != wanted.lower():
        raise ValueError('Settings-Rücklesung fehlgeschlagen')


def profile_settings(original, mode):
    data = bytearray.fromhex(original)
    # Byte schema shared with the firmware setup wizard. Keep physical layout.
    updates = {1: int(mode == 'master'), 2: 2 if mode == 'master' else 1,
               3: 255, 8: 1, 24: int(mode != 'master'), 29: 0, 31: 0,
               34: 0, 35: 0, 36: 0, 42: 0, 48: 0, 49: 0,
               52: int(mode == 'ppqn'), 53: 2, 59: 0}
    for index, value in updates.items():
        data[index] = value
    return data.hex()


FX = {ch: {'DLAY': 0} for ch in range(1, 9)}
FX[2].update(RVRB=12, HCUT=20)


class ConfigConnection:
    """Standard firmware exposes CONFIG and binary pattern transfer on USB."""
    def __init__(self):
        self.lock = threading.RLock()
        self.serial = None

    def connect(self, port):
        self.serial = serial.Serial(port, 115200, timeout=.25, write_timeout=2, exclusive=True)
        time.sleep(.05)
        return self.get_state()

    def get_state(self):
        return config(self, 'GET')

    def disconnect(self):
        if self.serial:
            self.serial.close()
            self.serial = None


class Instrument:
    def __init__(self, port, folder):
        self.remote = ToernRemote()
        self.width = None
        self.manual = False
        self.panel = Panel(self.remote)
        self.port = port
        self.folder = folder

    def verify_kit_files(self, number):
        found = set()
        # The firmware looks for each sample in the new and then the legacy folder.
        with self.remote.lock:
            for folder in (f'/kits/{number}', f'/{number}'):
                usb = self.remote.serial
                usb.write(f'LIST {folder}\n'.encode())
                while True:
                    line = read_line(usb)
                    if line in ('OK', 'ERR NOT_FOUND', 'ERR NOT_DIR'):
                        break
                    if line.startswith('ERR'):
                        raise ValueError(f'{folder}: {line}')
                    fields = line.split(' ', 3)
                    if len(fields) == 4 and fields[0] == 'F' and int(fields[1]) > 44:
                        found.add(fields[3].lower())
                missing = [f'{ch}.wav' for ch in range(1,9) if f'{ch}.wav' not in found]
                if not missing:
                    return
        raise ValueError(f'KIT {number} auf SD unvollständig: ' + ', '.join(missing))

    def load_kit(self, number):
        panel = self.panel
        panel.draw()
        panel.press('touch', 2)
        menu = self.remote.request('MENUS')
        if not menu['active'] or menu['group'] != 'ROOT':
            raise ValueError('KIT-Menü nicht erreichbar')
        panel.position(4, next(entry['index'] for entry in menu['items'] if entry['name'] == 'KIT'))
        if panel.press('button', 4)['mode'] != 'SET_SAMPLEPACK':
            raise ValueError('KIT-Auswahl nicht bestätigt')
        panel.position(4, number)
        if self.remote.get_state()['browsed_kit'] != number:
            raise ValueError('Falscher Kit-Slot')
        try:
            panel.press('button', 1)
        except (RuntimeError, TimeoutError):
            # SD loading can outlive the REMOTE lease. Only re-read after reconnect.
            self.remote.connect(self.port)
        state = self.remote.get_state()
        if state['kit'] != number:
            raise ValueError(f'KIT {number} nicht geladen')
        if state['mode'] == 'SET_SAMPLEPACK':
            panel.press('button', 4)
        panel.draw()

    def connect(self):
        try:
            return self.remote.connect(self.port)
        except DeviceRejected as exc:
            if str(exc) != 'DISABLED':
                raise
            self.manual = True
            self.remote = ConfigConnection()
            return self.remote.connect(self.port)

    def performance(self):
        if self.manual:
            return dict(playing=self.remote.get_state()['playing'], midi=config(self.remote, 'MIDI'))
        return self.remote.request('PERF')

    def snapshot(self, auto_kit, manual_setup):
        state = self.connect()
        if self.manual:
            manual_setup()
            state = self.remote.get_state()
            auto_kit = False
        if (not self.manual and not auto_kit and state['kit'] != 1) or state['playing']:
            raise ValueError('Bitte KIT 1 laden und PLAY stoppen. Siehe Vorbereitung.')
        config(self.remote, 'STOP')  # Also rejects ongoing recording.
        fx = {}
        for ch, params in (() if self.manual else FX.items()):
            pages = self.remote.request('FILTERS', ch)['pages']
            values = {s['name']: s['value'] for p in pages for s in p['sliders']}
            fx[ch] = {name: values[name] for name in params}
        if auto_kit and not 1 <= state['kit'] <= 999:
            raise ValueError('Für automatisches KIT-Laden zuerst ein nummeriertes Ausgangskit sichern.')
        self.verify_kit_files(1)
        if auto_kit and state['kit'] != 1:
            self.verify_kit_files(state['kit'])
        original = pattern(self.remote)
        saved_hex = config(self.remote, 'GET')['hex']
        layout = bytes.fromhex(saved_hex)[13]
        self.width = {1:16, 2:32, 3:16, 4:32}[layout]
        (self.folder/'original.pat').write_bytes(original)
        save_json(self.folder/'backup.json', dict(port=self.port, firmware=state['firmware'],
                  hex=saved_hex, kit=state.get('kit'), auto_kit=auto_kit, fx=fx, crc=zlib.crc32(original)))
        (self.folder/'restore-pending').touch()
        return state['firmware']

    def prepare(self, mode):
        original = json.loads((self.folder/'backup.json').read_text())
        config(self.remote, 'STOP')
        settings(self.remote, profile_settings(original['hex'], mode))
        for ch, values in (() if self.manual else FX.items()):
            pages = self.remote.request('FILTERS', ch)['pages']
            actual = {s['name']: s['value'] for p in pages for s in p['sliders']}
            if any(actual[name] != value for name, value in values.items()):
                self.panel.set_values(ch, **values)
        fixture = load_test_pattern(self.width)
        put_pattern(self.remote, fixture)
        if pattern(self.remote) != fixture:
            raise ValueError('Testpattern nicht vollständig zurückgelesen')
        if self.manual:
            return  # The verified pattern image includes the tempo.
        self.panel.draw()
        self.panel.position(1, 1)
        if self.remote.get_state()['bpm'] != BPM:
            raise ValueError('120 BPM nicht bestätigt')

    def restore(self):
        backup = json.loads((self.folder/'backup.json').read_text())
        original = (self.folder/'original.pat').read_bytes()
        if zlib.crc32(original) != backup['crc']:
            raise ValueError('Sicherung beschädigt')
        if self.remote.serial is None:
            self.connect()
        if self.remote.get_state()['firmware'] != backup['firmware']:
            raise ValueError('Firmware der Sicherung stimmt nicht überein')
        config(self.remote, 'STOP')
        if backup.get('auto_kit') and self.remote.get_state()['kit'] != backup['kit']:
            self.load_kit(backup['kit'])
        put_pattern(self.remote, original)
        if pattern(self.remote) != original:
            raise ValueError('Pattern-Wiederherstellung fehlgeschlagen')
        for ch, params in backup['fx'].items():
            pages = self.remote.request('FILTERS', int(ch))['pages']
            actual = {s['name']: s['value'] for p in pages for s in p['sliders']}
            if any(actual[k] != v for k,v in params.items()):
                self.panel.set_values(int(ch), **params)
        settings(self.remote, backup['hex'])
        (self.folder/'restore-pending').unlink()
