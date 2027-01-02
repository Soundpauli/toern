#!/bin/bash
set -e
cd "$(dirname "$0")"
if [ ! -x .venv/bin/python ]; then
  for interpreter in python3 /opt/homebrew/bin/python3.12 /usr/local/bin/python3 /opt/homebrew/bin/python3; do
    if "$interpreter" -c 'import sys; sys.exit(sys.version_info < (3,10))' 2>/dev/null; then
      "$interpreter" -m venv .venv
      break
    fi
  done
  if [ ! -x .venv/bin/python ]; then
    echo "Python 3.10 oder neuer installieren und den Starter erneut öffnen."
    exit 1
  fi
fi
if ! .venv/bin/python -c 'import numpy, scipy.signal, soundfile, sounddevice, rtmidi, serial' 2>/dev/null; then
  .venv/bin/python -m pip install -r requirements.txt
fi
exec .venv/bin/python bench_server.py --open
