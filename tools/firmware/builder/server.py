#!/usr/bin/env python3
"""Loopback-only queued firmware builder. No request can supply code or shell flags."""
import configparser
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import queue
import re
import shutil
import signal
import subprocess
import threading
import time
from urllib.parse import urlsplit
import app_generator
from catalog import normalize, flags, key, default_config

SOURCE = Path(os.environ.get('TOERN_SOURCES', '/opt/toern-firmware/sources'))
STATE = Path(os.environ.get('TOERN_STATE', '/var/lib/toern-firmware'))
PIO = os.environ.get('TOERN_PIO', '/opt/toern-firmware/venv/bin/pio')
ALLOWED_ORIGINS = {'https://firmware.toern.app', 'https://firmware.toern.live', 'https://firmware.tyng.app'}
MANIFEST = {}
LOCK = threading.RLock()
JOBS = {}
QUEUE = queue.Queue(maxsize=12)
RATES = {}

def save(job):
    p = STATE/'jobs'/job['id']
    p.mkdir(parents=True, exist_ok=True)
    temp = p/'job.tmp'
    temp.write_text(json.dumps(job))
    temp.replace(p/'job.json')

def prepare(config):
    channel = config['channel']
    source = MANIFEST['channels'][channel]['source']
    dest = STATE/'work'/f'{channel}-{source[:16]}'
    if not dest.exists():
        shutil.copytree(SOURCE/channel/'platformio', dest)
        (dest/'original.ini').write_bytes((dest/'platformio.ini').read_bytes())
    parser = configparser.ConfigParser(interpolation=None, inline_comment_prefixes=(';',))
    parser.read(dest/'original.ini')
    original_flags = parser['env:teensy41']['build_flags'].splitlines()
    overrides = flags(config)
    selected = [line for line in original_flags if line.strip() and not line.lstrip().startswith(';')
                and not any(re.search(r'\b'+re.escape(name)+r'\b', line) for name in overrides)
                and 'USBHOST_PRINT_DEBUG' not in line]
    selected += [f'-D {name}={value}' for name,value in overrides.items()]
    parser['env:custom'] = {'extends': 'env:teensy41', 'build_flags': '\n'+'\n'.join(selected)}
    with (dest/'platformio.ini').open('w') as stream:
        parser.write(stream)
    return dest

def compile_job(job):
    job.update(status='building', started=int(time.time()))
    save(job)
    dest = prepare(job['config'])
    directory = STATE/'jobs'/job['id']
    log = directory/'build.log'
    env = dict(os.environ, PLATFORMIO_CORE_DIR=str(STATE/'cores'/job['config']['channel']), PLATFORMIO_SETTING_ENABLE_TELEMETRY='no', GIT_TERMINAL_PROMPT='0')
    with log.open('wb') as output:
        proc = subprocess.Popen([PIO, 'run', '-d', str(dest), '-e', 'custom', '-j', '2'], stdout=output, stderr=subprocess.STDOUT, env=env, start_new_session=True)
        try:
            code = proc.wait(timeout=1200)
        except subprocess.TimeoutExpired:
            os.killpg(proc.pid, signal.SIGTERM)
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()
            code = -1
            job['error'] = 'Build timed out after 20 minutes. Try a smaller configuration.'
    text = log.read_text(errors='replace')
    job['log'] = text[-18000:]
    hexfile = dest/'.pio/build/custom/firmware.hex'
    if code == 0 and hexfile.exists():
        shutil.copyfile(hexfile, directory/'firmware.hex')
        job.update(status='ready', sha256=hashlib.sha256(hexfile.read_bytes()).hexdigest(), bytes=hexfile.stat().st_size)
        # Teensy linker size report includes real ITCM/DTCM headroom.
        job['memory'] = '\n'.join(line for line in text.splitlines() if any(token in line for token in ('RAM1:', 'RAM2:', 'FLASH:', 'Memory Usage', 'free for local variables')))
    else:
        job.update(status='failed', error=job.get('error', 'This configuration did not compile. Memory-heavy combinations may exceed RAM1; reduce apps, reverb quality or audio blocks. See the compiler output.'))
    job['finished'] = int(time.time())
    save(job)
    # Keep HEX + metadata, not unbounded compiler logs/artifacts per request.
    log.unlink(missing_ok=True)

def worker():
    while True:
        job = QUEUE.get()
        try:
            compile_job(job)
        except Exception as error:
            job.update(status='failed', error='Builder error: '+str(error), finished=int(time.time()))
            save(job)
        finally:
            QUEUE.task_done()

def create_job(raw, ip):
    config = normalize(raw)
    release = MANIFEST['channels'][config['channel']]
    identity = key(config, release['source'])
    with LOCK:
        if identity in JOBS:
            old = JOBS[identity]
            if old['status'] != 'failed' or time.time()-old.get('finished',0) < 30:
                return old
        if len(JOBS) >= 500:
            raise OverflowError('Build cache is full; please contact the maintainer.')
        now = time.time()
        for address in list(RATES):
            if not RATES[address] or RATES[address][-1] < now-3600:
                del RATES[address]
        rate = [t for t in RATES.get(ip, []) if t > now-3600]
        if len(rate) >= 6 or sum(t > now-60 for t in rate) >= 2:
            raise OverflowError('Please wait before requesting another new build (2/minute, 6/hour). Cached builds remain available.')
        if QUEUE.full():
            raise OverflowError('Build queue is full. Please try again later.')
        job = dict(id=identity, config=config, release=release, flags=flags(config), status='queued', created=int(now))
        JOBS[identity] = job
        save(job)
        RATES[ip] = rate+[now]
        QUEUE.put_nowait(job)
        return job

class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(15)
    server_version = 'ToernBuilder/1'
    def respond(self, status, value, content='application/json'):
        data = json.dumps(value).encode() if content == 'application/json' else value
        self.send_response(status)
        self.send_header('Content-Type', content)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        if content == 'application/octet-stream':
            self.send_header('Content-Disposition', 'attachment; filename="toern-'+self.path.split('/')[-2]+'.hex"')
        self.end_headers()
        self.wfile.write(data)
    def do_GET(self):
        route = urlsplit(self.path).path
        if route == '/api/firmware/catalog':
            return self.respond(200, MANIFEST)
        match = re.fullmatch(r'/api/firmware/jobs/([a-f0-9]{64})(/firmware.hex)?', route)
        if not match or match[1] not in JOBS:
            return self.respond(404, {'error': 'Build not found'})
        job = JOBS[match[1]]
        if match[2]:
            if job['status'] != 'ready':
                return self.respond(409, {'error': 'Build is not ready'})
            return self.respond(200, (STATE/'jobs'/job['id']/'firmware.hex').read_bytes(), 'application/octet-stream')
        result = dict(job)
        with LOCK:
            result['position'] = 1+sum(j['status'] in ('queued','building') and j['created'] < job['created'] for j in JOBS.values()) if job['status'] == 'queued' else 0
        self.respond(200, result)
    def do_POST(self):
        app_request = self.path == '/api/firmware/your-app'
        if not app_request and self.path != '/api/firmware/jobs':
            return self.respond(404, {'error': 'Unknown endpoint'})
        if self.headers.get('Origin') not in ALLOWED_ORIGINS:
            return self.respond(403, {'error': 'Open the firmware tool to make this request'})
        if self.headers.get('Content-Type','').split(';')[0] != 'application/json':
            return self.respond(415, {'error': 'Expected JSON'})
        try:
            size = int(self.headers.get('Content-Length', '0'))
            if not 0 < size <= (16384 if app_request else 4096):
                raise ValueError('Invalid request size')
            # Apache replaces this header with the actual client address.
            ip = self.headers.get('X-Toern-Client-IP', self.client_address[0])
            data = json.loads(self.rfile.read(size))
            if app_request:
                return self.respond(200, app_generator.generate(data, ip, SOURCE))
            job = create_job(data, ip)
            self.respond(200 if job['status'] == 'ready' else 202, job)
        except (ValueError, TypeError) as error:
            self.respond(400, {'error': str(error)})
        except app_generator.GeneratorError as error:
            self.respond(error.status, {'error': str(error)})
        except OverflowError as error:
            self.respond(429, {'error': str(error)})

def main():
    global MANIFEST
    MANIFEST = json.loads((SOURCE/'releases.json').read_text())
    for channel,release in MANIFEST['channels'].items():
        digest = hashlib.sha256()
        folder = SOURCE/channel
        for file in sorted((folder/'platformio').rglob('*')):
            if file.is_file():
                digest.update(str(file.relative_to(folder)).encode()+b'\0'+file.read_bytes())
        if digest.hexdigest() != release['source']:
            raise RuntimeError('Source snapshot digest mismatch: '+channel)
    MANIFEST['defaults'] = {channel: {hardware: key(normalize(default_config(channel, hardware)), release['source']) for hardware in ('normal','modular')} for channel,release in MANIFEST['channels'].items()}
    (STATE/'jobs').mkdir(parents=True, exist_ok=True)
    for path in (STATE/'jobs').glob('*/job.json'):
        job = json.loads(path.read_text())
        if job['status'] in ('building','queued'):
            job.update(status='failed', error='Build interrupted by server restart. Change the configuration or contact the maintainer to retry.')
            save(job)
        JOBS[job['id']] = job
    threading.Thread(target=worker, daemon=True).start()
    ThreadingHTTPServer(('127.0.0.1', int(os.environ.get('PORT','8876'))), Handler).serve_forever()

if __name__ == '__main__':
    main()
