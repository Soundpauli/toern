"""Render product detail images from the current assembled GLB model pack.

Run this script and open http://127.0.0.1:3815/helpers/render-hardware.html.
Only this local server accepts the renderer's WebP uploads.
"""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import hashlib
import json
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PACK = ROOT / 'board-explorer/assets/toern-models.zip'
NAMES = {'pcb', 'sockets', 'headers', 'matrix', 'audio', 'midi', 'housing',
         'encoder', 'headphones', 'usb', 'speaker', 'amplifier', 'power', 'touch', 'connectors'}
with zipfile.ZipFile(PACK) as archive:
    MODEL = archive.read('assemblies/desktop.glb')
MODEL_HASH = hashlib.sha256(MODEL).hexdigest()


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT), **kwargs)

    def do_GET(self):
        if self.path == '/__hardware/desktop.glb':
            self.send_response(200)
            self.send_header('Content-Type', 'model/gltf-binary')
            self.send_header('Content-Length', str(len(MODEL)))
            self.end_headers()
            self.wfile.write(MODEL)
        else:
            super().do_GET()

    def do_POST(self):
        name = self.path.removeprefix('/__hardware/')
        size = int(self.headers.get('Content-Length', 0))
        if name not in NAMES or not 12 <= size <= 5 * 1024 * 1024:
            self.send_error(400)
            return
        content = self.rfile.read(size)
        if content[:4] != b'RIFF' or content[8:12] != b'WEBP':
            self.send_error(400)
            return
        path = ROOT / 'assets/img' / f'hardware-{name}.webp'
        path.write_bytes(content)
        manifest_path = ROOT / 'assets/img/hardware-model-images.json'
        manifest = json.loads(manifest_path.read_text()) if manifest_path.exists() else {}
        manifest[path.name] = {'assembly': 'desktop', 'assembly_sha256': MODEL_HASH,
                               'image_sha256': hashlib.sha256(content).hexdigest()}
        manifest_path.write_text(json.dumps(manifest, indent=2) + '\n')
        print(f'Rendered {path.name}: {len(content)} bytes', flush=True)
        self.send_response(200)
        self.end_headers()
        self.wfile.write(b'OK')


if __name__ == '__main__':
    print('Open http://127.0.0.1:3815/helpers/render-hardware.html', flush=True)
    ThreadingHTTPServer(('127.0.0.1', 3815), Handler).serve_forever()
