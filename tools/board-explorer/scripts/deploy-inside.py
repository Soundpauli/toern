"""Publish the standalone explorer, preserving its sidebar/canvas layout."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

SOURCE = Path(__file__).resolve().parents[1]
DESTINATION = 'root@tyng.app:/var/www/inside.toern.live/'
subprocess.run([sys.executable, str(SOURCE / 'scripts/check-model-pack.py')], check=True)

# The marketing website copy is an iframe embed with different layout rules.
# Stage the standalone entry point and runtime assets together to avoid mixing
# that embed HTML with this site's full component catalog.
html = (SOURCE / 'index.html').read_text()
assert '<body>' in html and 'embed.css' not in html
with tempfile.TemporaryDirectory(prefix='toern-inside-') as directory:
    staging = Path(directory)
    staging.chmod(0o755)  # rsync also applies the source directory's permissions.
    for source in [SOURCE / 'index.html', *SOURCE.glob('*.css'), *SOURCE.glob('*.js')]:
        shutil.copy2(source, staging / source.name)
    for name in ('assets', 'vendor'):
        shutil.copytree(SOURCE / name, staging / name)
    subprocess.run(['rsync', '-az', str(staging) + '/', DESTINATION], check=True)
print('Published standalone explorer to https://inside.toern.live/')
