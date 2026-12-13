#!/usr/bin/env python3
"""Export pinned sources without changing the working checkout."""
import hashlib
import io
import json
import shutil
from pathlib import Path
import subprocess
import sys
import tarfile
from app_generator import framework_reference
from catalog import APPS, DEFAULT_APPS

root = Path(__file__).resolve().parents[3]
out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
stable = subprocess.check_output(['git', 'rev-parse', '782d781'], cwd=root, text=True).strip()
manifest = {'channels': {}, 'apps': [dict(id=a, name=n, description=d, flag='TOERN_APP_'+a) for a,n,d in APPS], 'defaultApps': DEFAULT_APPS}
for channel in ('default', 'beta'):
    folder = out / channel
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir()
    if channel == 'default':
        archive = subprocess.check_output(['git', 'archive', stable, 'platformio'], cwd=root)
        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
            tar.extractall(folder, filter='data')
    else:
        names = subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard','platformio'], cwd=root, text=True).splitlines()
        for name in sorted(set(names)):
            src = root / name
            if not src.is_file() or name.endswith('toern.ino.cpp'):
                continue
            dest = folder / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(src.read_bytes())
    digest = hashlib.sha256()
    for file in sorted((folder/'platformio').rglob('*')):
        if file.is_file():
            digest.update(str(file.relative_to(folder)).encode()+b'\0'+file.read_bytes())
    sketch = (folder/'platformio/toern.ino').read_text()
    import re
    manifest['channels'][channel] = dict(version=re.search(r'#define\s+VERSION\s+"([^"]+)"',sketch)[1],
        commit=stable if channel == 'default' else subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),
        source=digest.hexdigest(), label='Default' if channel == 'default' else 'Beta',
        branch='782d781' if channel == 'default' else 'codex/framework-standalone-apps (current snapshot)')
(out/'app-reference.txt').write_text(framework_reference(out/'beta/platformio', root/'docs/devdocs/docs'))
(out/'releases.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest['channels'],indent=2))
