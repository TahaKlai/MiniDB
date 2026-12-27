# Project status

[v0.1.0](https://github.com/TahaKlai/MiniDB/releases/tag/v0.1.0) shipped at 4752b125ddb41a90b7cf247b4d91fca389058cf5. [CI passed](https://github.com/TahaKlai/MiniDB/actions/runs/52168813276). Downloaded both assets, verified SHA256SUMS and reran smoke.py from a fresh extraction on Ubuntu 24.04 WSL2. Profile entry verified. The single-session engine has no page reclamation or power-loss qualification. Next exercise the empty-leaf case in GUIDE.md.

## Milestone log

1. SQL milestone. cmake -S . -B build && cmake --build build && python3 test.py build/minidb checks statement atomicity and typed execution. In-memory only. Next implement paged storage.
2. Same build and test passed with 3,000 shuffled keys, splits, deletes and reopened ranges. Direct flush has no crash protection yet. Next add redo recovery.
3. cmake -S . -B build-test -DCRASH_TEST=ON -DSAN=ON && cmake --build build-test, then python3 test.py build-test/minidb and python3 crash.py build-test/minidb passed. Process exits only. Next connect Studio.
4. bash start.sh and python browser_test.py passed in Chrome at 1440 and 390 px. Studio shares one disposable session. Next qualify the archive and run CI.
5. python3 diff.py build-test/minidb, python3 bench.py build-release/minidb and bash package.sh passed including clean extraction, CLI reopen, demo and rejected HTTP requests. Linux x86-64 only. Next check exact-commit Actions and published download before updating profile.
