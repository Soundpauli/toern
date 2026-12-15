"""Verify model ZIP integrity, required meshes, scale and bundled source freshness."""
from pathlib import Path
import hashlib
import json
import struct
import zipfile

SOURCE = Path(__file__).resolve().parents[1]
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
        if layout == 'desktop':
            assert {'BAT1', 'SPK1', 'MATRIX', 'PJ3', 'PJ4', 'PJ5', *[f'TOUCH{i}' for i in range(1, 6)]} <= refs
        for material in document.get('materials', []):
            assert all(0 <= value <= 1 for value in material.get('pbrMetallicRoughness', {}).get('baseColorFactor', []))
print('Model pack: ZIP, hashes, source freshness, all assemblies, accessory meshes and metre scale verified.')
