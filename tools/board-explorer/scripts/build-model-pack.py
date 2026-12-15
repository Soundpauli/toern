"""Serve the local browser exporter and package all three assemblies into a ZIP.

Run this script, open its printed URL and click Build model pack. Export is kept
in the browser so procedural geometry and textures match the live viewer.
"""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import hashlib
import json
import tempfile
import zipfile

SOURCE = Path(__file__).resolve().parents[1]
REPO = SOURCE.parents[1]
LAYOUTS = ('desktop', 'modular', 'minimal')
ARCHIVE = SOURCE / 'assets' / 'toern-models.zip'


def package(exports):
    files = {f'assemblies/{layout}.glb': path for layout, path in exports.items()}
    for path in [SOURCE / 'index.html', *SOURCE.glob('*.js'), *SOURCE.glob('*.css')]:
        files[f'viewer/{path.name}'] = path
    for directory in ('assets', 'vendor'):
        for path in (SOURCE / directory).rglob('*'):
            if path.is_file() and path != ARCHIVE:
                files[f'viewer/{path.relative_to(SOURCE)}'] = path
    for name in ('EncoderI2Cv21.step', 'RGB encoder.step'):
        files[f'source/encoder/{name}'] = REPO / 'hardware/PCB/i2cencoder_v2_1/extra/upstream/Hardware/STEP' / name
    notices = {
        'LICENSE.txt': REPO / 'LICENSE',
        'third-party/NOTICE.md': REPO / 'hardware/PCB/toern_revJ/models3d/NOTICE.md',
        'third-party/Teensy-LICENSE.txt': REPO / 'hardware/PCB/toern_revJ/models3d/Teensy-LICENSE.txt',
        'third-party/KiCad-LICENSE.md': REPO / 'hardware/PCB/toern_revJ/models3d/KiCad/LICENSE.md',
        'third-party/CC-BY-SA-4.0.txt': REPO / 'hardware/PCB/toern_revJ/models3d/KiCad/CC-BY-SA-4.0.txt',
    }
    files.update(notices)
    readme = '''TŒRN model pack — https://inside.toern.live/

assemblies/desktop.glb   Complete desktop assembly, including all accessories.
assemblies/modular.glb   Complete 36 HP modular assembly, including harnesses.
assemblies/minimal.glb   Minimal mechanical concept.

GLB files contain named component nodes, meshes, materials and textures. Import
into a glTF 2.0 compatible 3D application and select/extract individual parts.
glTF units are metres. Assemblies are exported in their assembled positions.
Procedural panels, knobs, touch studs, speaker, battery and cables are included.
Browser-specific LED diffusion and lighting shaders are not portable to glTF.
These visualization meshes are not manufacturing CAD or certified dimensions.

viewer/ includes the original carrier/encoder GLBs, housing geometry data and
procedural model source, plus the standalone viewer and its dependencies.
Run `python3 -m http.server 8000 --directory viewer` and open
http://localhost:8000 to view the source models offline.
source/encoder/ contains the original DuPPa STEP source used for conversion.
manifest.json records the SHA-256 hash and size of each bundled file.

Licenses and attribution: preserve LICENSE.txt, third-party/, and the encoder
and Three.js notices in viewer/. Third-party models retain their own terms;
this pack does not grant or change their licenses. See third-party/NOTICE.md
for the existing provenance/redistribution review, including unresolved items.
'''
    manifest = {}
    with tempfile.NamedTemporaryFile(dir=ARCHIVE.parent, suffix='.zip', delete=False) as temporary:
        temporary_path = Path(temporary.name)
    try:
        with zipfile.ZipFile(temporary_path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
            for name, path in sorted(files.items()):
                content = path.read_bytes()
                archive.writestr(name, content)
                manifest[name] = {'bytes': len(content), 'sha256': hashlib.sha256(content).hexdigest()}
            archive.writestr('README.txt', readme)
            archive.writestr('manifest.json', json.dumps(manifest, indent=2) + '\n')
        with zipfile.ZipFile(temporary_path) as archive:
            assert archive.testzip() is None
        temporary_path.replace(ARCHIVE)
    finally:
        temporary_path.unlink(missing_ok=True)
    print(f'Built {ARCHIVE.name}: {ARCHIVE.stat().st_size / 1024 / 1024:.1f} MiB', flush=True)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='toern-model-exports-') as directory:
        exports = {}

        class Handler(SimpleHTTPRequestHandler):
            def __init__(self, *args, **kwargs):
                super().__init__(*args, directory=str(SOURCE), **kwargs)

            def do_POST(self):
                layout = self.path.removeprefix('/__model_pack/')
                size = int(self.headers.get('Content-Length', 0))
                if layout not in LAYOUTS or not 12 <= size <= 512 * 1024 * 1024:
                    self.send_error(400)
                    return
                content = self.rfile.read(size)
                if content[:4] != b'glTF' or int.from_bytes(content[4:8], 'little') != 2 or int.from_bytes(content[8:12], 'little') != len(content):
                    self.send_error(400, 'Invalid GLB')
                    return
                if layout == LAYOUTS[0]:
                    exports.clear()
                path = Path(directory) / f'{layout}.glb'
                path.write_bytes(content)
                exports[layout] = path
                if all(layout in exports for layout in LAYOUTS):
                    package(exports)
                self.send_response(200)
                self.end_headers()
                self.wfile.write(b'OK')

        print('Open http://127.0.0.1:3814/scripts/build-model-pack.html and click Build model pack.', flush=True)
        ThreadingHTTPServer(('127.0.0.1', 3814), Handler).serve_forever()
