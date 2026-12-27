# What does the index avoid?

![Page visits by table size and number of selected keys](chart.svg)

At 100,000 rows a warm point query visited 3 pages versus 1,888 for a scan. Median executor plus encoding time was 21 µs versus 38,183 µs. Returning 10,000 rows raised indexed work to 192 visits and 7,215 µs. Fresh-process indexed point latency measured at the client was 145 µs median and 168 µs p95. These results describe one machine and this implementation.

[All medians and p95](RESULTS.md) · [Raw samples](raw.csv)

Run `python3 bench.py build-release/minidb` after a Release build. This replaces the CSV, table and chart. Run `python3 chart.py` to regenerate summaries alone.

- Ryzen 5 5600H, Ubuntu 24.04 WSL2, kernel 6.6.87.2, x86-64, GCC 13.3, CMake 3.31.6 Release with -O3 -DNDEBUG and GNU C++20. SQLite 3.45.1 via Python sqlite3. Temporary databases in Linux /tmp.
- Deterministic ascending orders from orders.py, no random seed. Tests use seed 27 for tree shuffling and 410 for SQL differential checks. Each size runs point, 1% and 10% contiguous ranges from the midpoint, returning complete rows in ID order. Every measured result is checked against SQLite for count, order and values.
- Two warmups per warm case, 11 timed repetitions per case. Fresh MiniDB starts a new process for each sample and completes BEGIN before timing. Fresh SQLite opens a new connection in the same Python process. No warmups there. OS caches persist. Larger scans exceed the 256-frame pool. Warm means repeated use, with no guarantee of residency.
- Client timing uses perf_counter_ns through decoded Python rows. MiniDB includes pipe, SQL parsing and JSON costs. SQLite uses an in-process prepared-statement cache and conversion to lists. Identical logical workload, different transport costs. SQLite is a reference, not a direct engine speed comparison. No SQLite internal times or page counts inferred.
- Core time uses steady_clock around execute including semantic resolution and JSON row encoding. It excludes parser, process launch, Studio, inspector and pipe. Visits count logical page requests including hits, not disk reads. Nearest-rank p95 is the maximum of 11. Fixed case order, scheduler noise, small sample count and synthetic locality limit generalization. No timing gate.
