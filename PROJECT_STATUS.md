1. SQL milestone. cmake -S . -B build && cmake --build build && python3 test.py build/minidb checks statement atomicity and typed execution. In-memory only. Next implement paged storage.
2. Same build and test passed with 3,000 shuffled keys, splits, deletes and reopened ranges. Direct flush has no crash protection yet. Next add redo recovery.
