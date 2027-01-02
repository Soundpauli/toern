"""Loopback HTTP surface for the standalone hardware runner."""
import argparse
from datetime import datetime
import json
import mimetypes
from pathlib import Path
import re
import signal
import sys
import threading
import uuid
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import unquote, urlsplit

import rtmidi
import sounddevice as sd
from serial.tools import list_ports

from device import Instrument, save_json
from runner import MODES, Run

HERE = Path(__file__).resolve().parent
RESULTS = HERE/'results'
LOCK = threading.Lock()
active = None
worker = None


def devices(refresh=False):
    # PortAudio takes a device inventory during initialization. CoreAudio hotplug
    # requires re-initializing that inventory while no capture/clock is open.
    if refresh:
        sd._terminate()
        sd._initialize()
    audio = list(sd.query_devices())
    def channels(key):
        return [dict(id=i, name=a['name']) for i,a in enumerate(audio) if a[key] >= 2]
    return dict(serial=[p.device for p in list_ports.comports() if p.vid == 0x16c0],
                input=channels('max_input_channels'), output=channels('max_output_channels'),
                midi_in=rtmidi.MidiIn().get_ports(), midi_out=rtmidi.MidiOut().get_ports())


def selection(data, ports):
    modes = data.get('modes')
    if not isinstance(modes, list) or not modes or any(m not in MODES for m in modes) or len(modes)!=len(set(modes)):
        raise ValueError('Mindestens ein gültiges Profil auswählen.')
    if data.get('seconds') not in (30, 1800, 5400, 7200, 10800):
        raise ValueError('Ungültige Testdauer.')
    for key in ['serial','input'] + (['output'] if 'ppqn' in modes else []) + (['midi_in'] if 'master' in modes and data.get('midi_in') else []) + (['midi_out'] if 'slave' in modes else []):
        choices = ports[key]
        if key in ('input','output'):
            choices = [d['id'] for d in choices]
        if data.get(key) not in choices:
            raise ValueError(f'Anschluss für {key} auswählen und Verkabelung prüfen.')
    if not isinstance(data.get('auto_kit', False), bool):
        raise ValueError('Ungültige Kit-Auswahl.')
    return {'auto_kit':data.get('auto_kit', False)} | {k:data.get(k) for k in ('modes','seconds','serial','input','output','midi_in','midi_out')}


def reports():
    rows = []
    for path in sorted(RESULTS.glob('*/report.json'), reverse=True):
        report = json.loads(path.read_text())
        rows.append(dict(id=path.parent.name, status=report['status'], phase=report['phase'],
                         pending=(path.parent/'restore-pending').exists()))
    return rows


def result_path(parts):
    if not parts or not re.fullmatch(r'\d{8}-\d{6}-[a-f0-9]{6}', parts[0]):
        raise ValueError('Ungültiger Lauf.')
    folder = RESULTS/parts[0]
    if not folder.is_dir():
        raise ValueError('Lauf fehlt.')
    return folder


def restore(folder, port):
    state = json.loads((folder/'report.json').read_text())
    instrument = Instrument(port, folder)
    try:
        instrument.restore()
        state.pop('restore_error', None)
        state['phase'] = 'Sicherung wiederhergestellt'
    except Exception as exc:
        state['restore_error'] = str(exc)
    finally:
        instrument.remote.disconnect()
        save_json(folder/'report.json', state)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        if not args or 'GET /api/' not in str(args[0]):
            super().log_message(fmt, *args)

    def send(self, code, body, mime='application/json'):
        if mime == 'application/json' and not isinstance(body, bytes):
            body = json.dumps(body).encode()
        self.send_response(code)
        self.send_header('Content-Type', mime)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.end_headers()
        self.wfile.write(body)

    def wav(self, file):
        # Safari probes audio sources with byte ranges before enabling playback.
        size = file.stat().st_size
        first, last = 0, size - 1
        requested = self.headers.get('Range')
        if requested:
            match = re.fullmatch(r'bytes=(\d*)-(\d*)', requested)
            if match and any(match.groups()):
                start, end = match.groups()
                first = int(start) if start else max(0, size-int(end))
                last = min(int(end), size-1) if start and end else size-1
            else:
                first = size
            if first > last:
                self.send_response(416)
                self.send_header('Content-Range', f'bytes */{size}')
                self.end_headers()
                return
        self.send_response(206 if requested else 200)
        self.send_header('Content-Type', 'audio/wav')
        self.send_header('Accept-Ranges', 'bytes')
        self.send_header('Content-Length', str(last-first+1))
        if requested:
            self.send_header('Content-Range', f'bytes {first}-{last}/{size}')
        self.end_headers()
        with file.open('rb') as audio:
            audio.seek(first)
            remaining = last - first + 1
            while remaining:
                chunk = audio.read(min(65536, remaining))
                if not chunk:
                    break
                self.wfile.write(chunk)
                remaining -= len(chunk)

    def local(self):
        return self.headers.get('Host') == f'127.0.0.1:{self.server.server_port}'

    def do_GET(self):
        if not self.local():
            return self.send(403, {})
        path = unquote(urlsplit(self.path).path)
        try:
            if path in ('/', '/ui.js', '/style.css'):
                file = HERE/('index.html' if path=='/' else path[1:])
            elif path == '/api/devices':
                with LOCK:
                    return self.send(200, devices(refresh=not (worker and worker.is_alive())))
            elif path == '/api/runs':
                return self.send(200, dict(rows=reports(), busy=bool(worker and worker.is_alive())))
            elif path.startswith('/results/'):
                parts = path.split('/')[2:]
                folder = result_path(parts)
                if parts[1:] == ['report.json']:
                    file = folder/'report.json'
                elif len(parts)==4 and parts[1] in MODES and parts[2] in ('pilot','last') and re.fullmatch(r'clip-\d{4,}\.wav|metrics\.jsonl', parts[3]):
                    file = folder.joinpath(*parts[1:])
                else:
                    return self.send(404,{})
            else:
                return self.send(404,{})
            if file.suffix == '.wav':
                return self.wav(file)
            self.send(200, file.read_bytes(), mimetypes.guess_type(file.name)[0] or 'application/octet-stream')
        except FileNotFoundError:
            self.send(404,{})
        except (BrokenPipeError, ConnectionResetError):
            pass
        except Exception as exc:
            self.send(400, dict(error=str(exc)))

    def do_POST(self):
        global active, worker
        if not self.local() or self.headers.get('Origin') != 'http://'+self.headers['Host'] or self.headers.get('Content-Type') != 'application/json':
            return self.send(403, {})
        try:
            size = int(self.headers.get('Content-Length', '0'))
            if not 0 < size < 4096:
                raise ValueError('Ungültige Anfrage.')
            data = json.loads(self.rfile.read(size))
            with LOCK:
                if self.path == '/api/ready' and active and data.get('id') == active.path.name and active.report.get('waiting_setup'):
                    active.ready.set()
                    return self.send(200, {})
                if self.path == '/api/cancel' and active and worker and worker.is_alive():
                    active.cancel.set()
                    return self.send(200, {})
                if worker and worker.is_alive():
                    return self.send(409, dict(error='Ein Lauf ist aktiv.'))
                if self.path == '/api/start':
                    selected = selection(data, devices())
                    if any(r['pending'] for r in reports()):
                        raise ValueError('Zuerst die ausstehende Sicherung wiederherstellen.')
                    name = datetime.now().strftime('%Y%m%d-%H%M%S-') + uuid.uuid4().hex[:6]
                    folder = RESULTS/name
                    folder.mkdir()
                    active = Run(folder, selected)
                    worker = threading.Thread(target=active.execute)
                elif self.path == '/api/restore':
                    folder = result_path([data['id']])
                    backup = json.loads((folder/'backup.json').read_text())
                    if not (folder/'restore-pending').exists() or backup['port'] not in devices()['serial']:
                        raise ValueError('Dasselbe TŒRN am ursprünglichen Anschluss verbinden.')
                    active = None
                    worker = threading.Thread(target=restore, args=(folder,backup['port']))
                else:
                    return self.send(404,{})
                worker.start()
                self.send(200, dict(id=folder.name))
        except Exception as exc:
            self.send(400, dict(error=str(exc)))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--open', action='store_true')
    args = parser.parse_args()
    url = 'http://127.0.0.1:8765'
    RESULTS.mkdir(exist_ok=True)
    try:
        server = ThreadingHTTPServer(('127.0.0.1',8765), Handler)
    except OSError:
        if args.open:
            webbrowser.open(url)
        sys.exit(f'Port 8765 ist bereits belegt. {url}')
    for row in reports():
        if row['status']=='RUNNING' or row['phase']=='Wiederherstellung':
            path = RESULTS/row['id']/'report.json'
            data = json.loads(path.read_text())
            data.update(status='REVIEW', phase='Messprozess unterbrochen')
            for sub in data['profiles']:
                if sub['status']=='RUNNING':
                    sub['status']='REVIEW'
            save_json(path, data)
    print(url, flush=True)
    if args.open:
        webbrowser.open(url)
    def shutdown(*_):
        if active:
            active.cancel.set()
        threading.Thread(target=server.shutdown, daemon=True).start()
    signal.signal(signal.SIGTERM, shutdown)
    signal.signal(signal.SIGINT, shutdown)
    try:
        server.serve_forever()
    finally:
        server.server_close()
        if worker:
            worker.join()


if __name__ == '__main__':
    main()
