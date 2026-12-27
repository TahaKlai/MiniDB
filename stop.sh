#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
python3 - <<'PY'
import os,pathlib,signal
p=pathlib.Path('studio.pid')
if not p.exists():raise SystemExit('Studio is not running here.')
pid=int(p.read_text())
fd=os.pidfd_open(pid)
args=pathlib.Path(f'/proc/{pid}/cmdline').read_bytes().split(b'\0')
if args[:2]!=[b'python3',os.fsencode(pathlib.Path('studio.py').resolve())]:
    raise SystemExit('PID mismatch. Refusing to stop.')
signal.pidfd_send_signal(fd,signal.SIGTERM)
PY
