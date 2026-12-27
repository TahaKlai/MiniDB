#!/usr/bin/env bash
set -eu
mkdir -p dist
work=$(mktemp -d)
name=minidb-linux-x86_64
mkdir "$work/$name"
cp -r build-release/minidb web orders.py studio.py start.sh stop.sh start.ps1 stop.ps1 README.md RELEASE.md GUIDE.md BENCHMARKS.md RESULTS.md chart.svg desktop.png mobile.png "$work/$name/"
tar czf "dist/$name.tar.gz" -C "$work" "$name"
(cd dist && sha256sum "$name.tar.gz" > SHA256SUMS && sha256sum -c SHA256SUMS)
mkdir "$work/check"
tar xzf "dist/$name.tar.gz" -C "$work/check"
python3 smoke.py "$work/check/$name"
python3 -c 'import shutil,sys;shutil.rmtree(sys.argv[1])' "$work"
