# Read a query from left to right

Try `EXPLAIN SELECT id FROM orders WHERE id >= 5020 AND id < 5028 ORDER BY id`.

1. In sql.hpp, Parser tokenizes the line, lowercases ASCII identifiers and converts integer literals with from_chars. Parser::parse builds a Statement containing two typed Conditions.
2. In main.cpp, Engine::run protects the previous private page map. Engine::execute resolves names with Table::index, checks types, then intersects primary key bounds to obtain 5020 through 5027. It checks predicates again on decoded rows.
3. In storage.hpp, Store::visit starts at the root. Node::route chooses the last lower fence at or below 5020. Pager::pin in pager.hpp checks dirty images first, then the clean cache, then the file. The leaf contains complete records. The next pointer supports longer ranges.
4. Engine::execute projects column zero and writes JSON. SCAN ignores the bounds during traversal and applies the same predicates. The reported page counter increments on each pin, including hits. It excludes .state inspection and startup. ORDER BY uses stable sorting when needed. LIMIT follows materialization.
5. In studio.py, handle compares both lists. web/app.js renders cells as text and uses .state for page metadata. Branches show child counts, leaves show key spans. The inspector samples adjacent leaves. For deeper trees the displayed branch and sample need not be directly connected.

## Grammar

```text
statement := create | insert | read | update | delete | BEGIN | COMMIT | ROLLBACK
create := CREATE TABLE name ( name INTEGER PRIMARY KEY [, name type]* )
type := INTEGER | TEXT ( positive_integer )
insert := INSERT INTO name VALUES tuple [, tuple]*
tuple := ( literal [, literal]* )
read := [EXPLAIN] [SCAN] SELECT (* | name [, name]*) FROM name [where]
        [ORDER BY name [ASC | DESC]] [LIMIT nonnegative_integer]
update := UPDATE name SET name = literal [, name = literal]* [where]
delete := DELETE FROM name [where]
where := WHERE condition [AND condition]*
condition := name (= | != | < | <= | > | >=) literal
```

Optional final semicolon. ASCII identifiers start with a letter or underscore, then letters, digits or underscores up to 32 bytes. Use signed decimal int64 or single-quoted UTF-8 with doubled apostrophes, e.g. 'O''Neil'. TEXT compares bytes, with a declared bound of 1–2000 bytes. No casts, defaults, comments or escaping with backslashes. First key immutable. Up to 32 columns. Syntax, unknown names, type and size errors discard the statement while retaining earlier transaction edits. Repeated SET targets apply in order. CLI lines up to 1 MiB, output guard near 8 MiB. Studio accepts one statement up to 4096 characters and displays 200 rows. Use the CLI for exact 64-bit numbers beyond JavaScript's safe range.

## Pages and recovery

Little endian, 4096 bytes. Last eight bytes store page number and FNV-1a checksum over the preceding 4092 bytes. Page zero holds a length-prefixed MiniDB1 magic, page and table counts, then names, roots and column descriptors. All lengths for strings are two bytes. IDs, counts in the catalog and widths are four bytes. One catalog page only.

Nodes start with L or I, a four-byte next ID, a two-byte count and two-byte offsets. Each packed cell uses an eight-byte signed key and a two-byte payload length. Leaves store remaining columns in schema order, eight bytes per integer and length-prefixed text, up to 1300 payload bytes combined. Branch payloads are child IDs. Space left equals 4088 minus header, slots and cells. Updates repack the page. Overflow splits near half by bytes and passes the right lower fence upward. A split root gains a parent. Deletes retain empty leaves and stable fences. Reinsertion reuses their space within the same interval. No merges, vacuum or free list. The .state CLI command checks fences, unique reachability, equal leaf depth and sibling order.

One process holds an exclusive advisory lock. Up to 256 clean immutable frames are cached. A shared pointer pins a frame against eviction. The first unpinned frame in ID order can be evicted. Dirty images are private and limited to 4096 distinct pages including allocations and schema. Statement snapshots share old images. This bounds dirty pages, not total memory. Queries and sorting materialize results.

Commit writes a WAL1 header, count, pairs of ID and sealed full page, then a checksum to a sibling .wal.tmp. After fsync, rename to .wal and directory fsync publish the commit. Only then may data pages be written. Recovery validates the complete published log before applying images at fixed offsets. After file fsync it unlinks the log and syncs the directory. A crash during replay permits repeating those writes. An unpublished temporary log is ignored and reused. Reserve both sibling names exclusively. Never move a database independently of its journal. An I/O error during commit terminates the process with an uncertain outcome. Reopen to recover. Power failure around publication before acknowledgment may leave either outcome. Requires honest sync, atomic same-directory rename and working locks. Checksums catch accidental damage on read. They do not authenticate or repair data.

## Three-minute walkthrough

- 0:00–1:00 Open Studio. Read the range aloud. Predict eight rows. Run Compare and explain why equal rows are the first check.
- 1:00–2:00 Select a leaf near 5020. Explain its free bytes, next link and the extra work of a scan. Change the range to return a single key.
- 2:00–3:00 Run BEGIN, DELETE FROM orders WHERE id=5020, SELECT * FROM orders WHERE id=5020, then ROLLBACK and repeat SELECT. Contrast discarding private images with the labeled recovery trace.

## Interview practice

1. Why cluster by key? One descent reaches the whole row, at the cost of moving records during splits.
2. Why fixed pages? Offsets are computed by multiplication and I/O has a predictable unit.
3. Why slots? Variable-length cells can move while a compact directory describes their positions.
4. What breaks with a high lower fence? Lookups can route left and miss existing keys.
5. What breaks with a stale sibling? Ranges can skip rows or loop. The inspector verifies leaf order.
6. Why retain empty leaves? Stable routing simplifies deletion but wastes space.
7. Why pin? Eviction must not invalidate a reader's page during decoding.
8. Why no undo log? Private edits never reach the main file before publication.
9. Why sync the directory? File sync alone does not guarantee persistence of the renamed journal entry.
10. Why might fewer visits yield little speedup? Returning many rows can dominate traversal and encoding time.

Exercise — Add a test in test.py that deletes every key of a middle leaf, inspects .state, then reinserts one key. Predict whether the page count changes. Check the ordered model again after reopening.
