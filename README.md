# MiniDB • Taha Klai

Follow a SQL query from text to a 4 KiB page. This small C++20 database implements its own parser, executor, clustered B+ tree and redo log. Studio puts the two access paths side by side. SQLite appears only in qualification and measurements.

![Studio comparing two paths over the same eight fictional orders](desktop.png)

[Mobile screenshot](mobile.png) · [Learning guide](GUIDE.md) · [Measurements](BENCHMARKS.md) · [Releases](https://github.com/TahaKlai/MiniDB/releases/tag/v0.1.0) · [CI](https://github.com/TahaKlai/MiniDB/actions)

## First minute

Use Ubuntu 24.04 x86-64, including Ubuntu under WSL2, with Python 3.12. Extract the Linux archive and run `bash start.sh` inside its folder. From a source checkout also install GCC 13, Make and CMake 3.22+.

```sh
git clone https://github.com/TahaKlai/MiniDB.git
cd MiniDB
bash start.sh
```

On Windows open PowerShell in the extracted folder or checkout and use `.\start.ps1` with the Ubuntu WSL distribution. Both scripts use that folder directly. A Windows drive maps to /mnt/<drive> in WSL. Keep durable CLI databases on a Linux filesystem with directory fsync and atomic rename. Stop from another terminal in the same folder with `bash stop.sh` or `.\stop.ps1`.

Open http://127.0.0.1:50920 and click **Compare scan & index**. The app verifies equal results, deletes one order inside a transaction and checks that rollback restores it. Reset replaces only Studio's temporary database. All tabs share this single session. The crash timeline illustrates a subprocess test. Studio has no crash control.

## Terminal

Use `./build-release/minidb sample.db` from source or `./minidb sample.db` in the archive. Supply a new path for this example. Redirect a script with `< queries.sql` or type one statement per line.

```sql
CREATE TABLE parcels(id INTEGER PRIMARY KEY, city TEXT(24))
INSERT INTO parcels VALUES (7,'Tunis'),(12,'Sfax')
EXPLAIN SELECT city FROM parcels WHERE id >= 10 ORDER BY id
```

The last JSON response includes `"rows":[["Sfax"]]`, a primary range plan, one page visit and one examined row. EXPLAIN executes the read. Prefix SELECT with SCAN to force a full leaf walk. Errors produce a JSON error object and processing continues. Check each response in scripts. EOF abandons open transactions. The default file is mini.db.

```mermaid
flowchart LR
  Studio --> Python[Loopback HTTP] --> CLI
  CLI --> Parser --> AST --> Executor --> Tree[Clustered B+ tree]
  Tree --> Pager --> WAL --> Pages
  Pages --> Pager
```

Supported SQL includes single-table projections, AND comparisons, one sort column, LIMIT, literal INSERT and UPDATE, DELETE and explicit transactions. See [grammar and limits](GUIDE.md). No joins, NULL, aggregates, concurrent writers or space reclamation. Designed for study and small trusted local inputs. Avoid sensitive data. No production durability claim.

## Verify from source

```sh
cmake -S . -B build-test -DSAN=ON -DCRASH_TEST=ON
cmake --build build-test
export UBSAN_OPTIONS=halt_on_error=1
for suite in test diff crash; do python3 "$suite.py" build-test/minidb || exit 1; done
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
bash package.sh
```

Keep port 50920 free for packaging. To repeat screenshot checks start a fresh Studio and run `python3 browser_test.py` with Playwright 1.66.1 and Chrome installed. This overwrites both PNGs. The standard library provides HTTP, subprocess management and the SQLite reference. Original SVG, CSS and synthetic orders. Background reading includes the [SQLite file format](https://www.sqlite.org/fileformat.html) and [Linux fsync manual](https://man7.org/linux/man-pages/man2/fsync.2.html). MiniDB uses an independent format.
