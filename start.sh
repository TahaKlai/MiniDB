#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
command -v python3 >/dev/null || { echo 'Install Python 3.10+'; exit 1; }
if command -v ss >/dev/null && [[ -n "$(ss -Hltn sport = :50920)" ]]; then
 ss -ltnp sport = :50920
 exit 1
fi
if [[ ! -x ./minidb ]]; then
 export PATH="$PWD/local/cmake/data/bin:$PATH"
 command -v cmake >/dev/null || { echo 'Need CMake 3.22+, make and GCC 13'; exit 1; }
 cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DSAN=OFF -DCRASH_TEST=OFF
 cmake --build build-release
fi
exec python3 "$PWD/studio.py"
