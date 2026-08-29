# Interview Notes — Database from Scratch (Akhil)

1. **What is a database?** A system that stores structured data reliably,
   durably, and queryably. This project is a minimal DBMS: SQL → parse →
   execute → pages on disk.

2. **Why build one from scratch?** To prove understanding of storage engines,
   parsing, serialization, and persistence — things ORMs hide.

3. **How does SQL parsing work here?** Two phases: the lexer converts the
   input string into tokens (keywords, identifiers, literals, symbols, with
   line/column info); a recursive-descent parser consumes tokens and builds
   typed query structs (CreateQuery, InsertQuery, ...). Invalid syntax
   produces errors with the offending token and line number.

4. **What is a storage engine?** The layer that maps logical rows to bytes on
   disk. Mine is `storage.c` + `table.c`: the pager reads/writes fixed 4096-byte
   pages; the table layer serializes rows into those pages.

5. **Why pages?** Disk I/O is block-based; fixed-size pages make addressing
   trivial (page N lives at offset N × 4096), simplify caching, and match how
   real engines (SQLite, InnoDB) organize data.

6. **How are rows serialized?** Per schema: INT → 4 bytes (memcpy of int32_t),
   TEXT → 2-byte length prefix + bytes. Deserialization is the mirror, with
   bounds checks. Variable-length text means row size varies.

7. **How does persistence work?** Every write goes through
   pager_write_page() into the file; the executor flushes after each
   statement. Page 0 is the catalog (schemas + first-page pointers). On
   reopen, the catalog is read back, so tables and rows survive restarts —
   verified by the restart test.

8. **What is an index?** A separate structure mapping key values to row
   locations so lookups avoid scanning every row. Currently I do a linear
   scan (O(n)); a B-Tree index would make it O(log n).

9. **Why B-Tree / B+ Tree?** Wide fan-out means shallow trees, so few disk
   reads per lookup; sorted keys support range queries; B+ Trees keep data
   only in leaves, making leaf scans efficient for ranges.

10. **Sequential scan vs indexed lookup?** Scan reads every row: O(n) pages.
    Indexed lookup descends the tree: O(log n) pages. At 1M rows that's the
    difference between reading ~thousands of pages and ~3–4.

11. **How does UPDATE work?** Load the table's rows, apply `SET col = value`
    to matching rows, rewrite the page chain, flush. (Real engines do
    in-place updates or MVCC; I chose rewrite for simplicity and correctness.)

12. **How does DELETE work?** Load rows, keep non-matching ones, rewrite the
    chain, free old pages logically by replacing them.

13. **On startup?** Open/create the file, read page 0; if the magic "SDB1"
    matches, load the catalog (tables, columns, page pointers); else
    initialize a fresh catalog.

14. **On shutdown?** Save the catalog, flush the pager, close the file.

15. **Performance improvements?** Buffer pool caching hot pages, B-Tree
    index, in-place updates, batched flushes, binary row format already used.

16. **Transactions?** A write-ahead log: log intent before applying changes,
    commit record marks durability; on crash, replay or undo from the log.

17. **Concurrency?** Start with table-level locks (single-writer), then
    MVCC: readers see snapshots, writers create new versions.

18. **Query optimizer?** Today the executor always full-scans. With an index,
    the planner would check predicate columns, choose index seek vs scan by
    estimated cost (rows × page reads).

19. **Current limitations?** Documented honestly in the README: SQL subset,
    two types, equality-only WHERE, linear scans, no transactions/concurrency.

20. **What did I learn?** How real databases map rows to bytes, why pages
    exist, parsing from first principles, careful C memory management
    (zero-warning build under -Wall -Wextra -Wpedantic), and why persistence
    testing matters.
