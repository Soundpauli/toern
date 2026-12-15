"""Verify model ZIP integrity, required meshes, scale and bundled source freshness."""
from pathlib import Path
import hashlib
import json
import struct
import zipfile

def multiply(a, b):
    return [sum(a[k * 4 + row] * b[column * 4 + k] for k in range(4))
            for column in range(4) for row in range(4)]


def transform(matrix, point):
    return [sum(matrix[k * 4 + row] * point[k] for k in range(3)) + matrix[12 + row]
            for row in range(3)]


SOURCE = Path(__file__).resolve().parents[1]
# Housing assets must be generated from the manufacturing files in this checkout.
for name in ('housing-32_16.json', 'housing-modular.json'):
    housing = json.loads((SOURCE / 'assets' / name).read_text())
    assert housing.get('sourceFiles'), f'Regenerate {name} to record DXF provenance'
    for relative, digest in housing['sourceFiles'].items():
        assert hashlib.sha256((SOURCE.parents[1] / relative).read_bytes()).hexdigest() == digest, f'Regenerate {name} after changing {relative}'
with zipfile.ZipFile(SOURCE / 'assets/toern-models.zip') as archive:
    assert archive.testzip() is None, 'Corrupt ZIP member'
    manifest = json.loads(archive.read('manifest.json'))
    for name, metadata in manifest.items():
        content = archive.read(name)
        assert len(content) == metadata['bytes'], name
        assert hashlib.sha256(content).hexdigest() == metadata['sha256'], name
        if name.startswith('viewer/'):
            source = SOURCE / name.removeprefix('viewer/')
            assert source.read_bytes() == content, f'Rebuild model pack after changing {source.name}'
    for name in ('README.txt', 'LICENSE.txt', 'third-party/NOTICE.md',
                 'viewer/assets/revj.glb', 'viewer/assets/encoder-module.glb',
                 'viewer/assets/rgb-encoder.glb', 'viewer/assets/encoder-LICENSE.txt',
                 'viewer/assets/encoder-NOTICE.txt', 'viewer/vendor/three/LICENSE'):
        assert name in archive.namelist(), name
    board = json.loads((SOURCE / 'assets/board-data.json').read_text())
    parts = {p['ref']: p for p in board['parts']}
    for layout in ('desktop', 'modular', 'minimal'):
        model = archive.read(f'assemblies/{layout}.glb')
        magic, version, length = struct.unpack_from('<4sII', model)
        assert (magic, version, length) == (b'glTF', 2, len(model)), layout
        json_length, chunk_type = struct.unpack_from('<II', model, 12)
        assert chunk_type == 0x4E4F534A
        document = json.loads(model[20:20 + json_length])
        root = document['nodes'][document['scenes'][0]['nodes'][0]]
        assert root['matrix'][0] == root['matrix'][5] == root['matrix'][10] == .001, 'glTF metre scale'
        assert len(document['meshes']) > 100, f'{layout} missing model geometry'
        refs = {node.get('extras', {}).get('ref') for node in document['nodes']}
        if layout in ('desktop','modular'):
            assert {'U6.HEADER1','U6.HEADER2','J28','J29','J30','J31'} <= refs, 'Teensy headers / four low-profile sockets missing'
        if layout == 'desktop':
            assert {'BAT1', 'SPK1', 'MATRIX', 'PJ3', 'PJ4', 'PJ5', *[f'TOUCH{i}' for i in range(1, 6)]} <= refs
        # Check assembled PHR port numbering/orientation against actual PCB pad
        # coordinates, including reversed J16 and the rotated J25/J26 headers.
        identity = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
        matrices = {}

        def visit(index, parent):
            node = document['nodes'][index]
            assert 'rotation' not in node and 'translation' not in node and 'scale' not in node
            world = multiply(parent, node.get('matrix', identity))
            matrices[index] = world
            for child in node.get('children', []):
                visit(child, world)

        assembly_index = document['scenes'][0]['nodes'][0]
        visit(assembly_index, identity)
        carrier_index = document['nodes'][assembly_index]['children'][0]
        for index, node in enumerate(document['nodes']):
            plug = node.get('extras', {}).get('jstPlug')
            if not plug or layout == 'minimal':
                continue  # The minimal concept deliberately relocates the PCB.
            part = parts[plug['ref']]
            pad = next(p for p in part['pads'] if p['number'] == '1')
            expected = transform(matrices[carrier_index], [pad['x'] / 1000, 9.6 / 1000, pad['z'] / 1000])
            actual = transform(matrices[index], plug['ports'][0])
            assert sum((a - b) ** 2 for a, b in zip(actual, expected)) < 1e-12, f"{layout} {plug['ref']} pin-1 port is not aligned with its PCB header"
        for material in document.get('materials', []):
            assert all(0 <= value <= 1 for value in material.get('pbrMetallicRoughness', {}).get('baseColorFactor', []))
print('Model pack: ZIP, hashes, source freshness, all assemblies, accessory meshes and metre scale verified.')
