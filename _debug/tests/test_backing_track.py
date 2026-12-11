#!/usr/bin/env python3
"""Exercise the actual SD WAV engine and BACK controls with an in-memory SD card."""
from pathlib import Path
import subprocess
import tempfile
import sys
repo = Path(__file__).resolve().parents[2]
fixture = Path(__file__).parent / 'fixtures' / 'backing_track'
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'backing-track-test'
    flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
    subprocess.run(['clang++', *flags, '-std=c++17', '-g', '-fsanitize=address,undefined',
                    '-I'+str(fixture), '-I'+str(repo/'platformio/apps/backing'),
                    '-I'+str(repo/'platformio/src'), '-I'+str(repo/'platformio'),
                    str(fixture/'harness.cpp'), str(repo/'platformio/src/play_sd_wav_preview.cpp'),
                    str(repo/'platformio/apps/backing/play_backing_track.cpp'), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
