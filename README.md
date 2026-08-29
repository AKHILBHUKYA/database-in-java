# Database from Scratch

By **Akhil**

## Overview

A small educational database engine written from scratch in C (C11), with no
external database libraries. It implements a SQL lexer, recursive-descent SQL
parser, CRUD query execution, page-based disk storage, and row serialization —
demonstrating how real DBMS fundamentals work at a systems level.

## Features

- SQL lexer with line/column tracking and meaningful errors
- Recursive-descent SQL parser (CREATE / INSERT / SELECT / UPDATE / DELETE)
- Table metadata with multiple tables
- CRUD operations with equality `WHERE` filtering
- Page-based storage (4096-byte pages) persisted to a single file
- Row serialization / deserialization to disk bytes
- Data survives restarts (real persistence, not in-memory only)
- Catalog (page 0) storing table schemas
- Error handling: duplicate tables, unknown tables/columns, syntax errors
- Integration test suite (`make test`)

## Architecture

```
SQL input
   ↓
Lexer  (src/lexer.c)
   ↓
Parser (src/parser.c)  →  Query structs
   ↓
Executor (src/executor.c)
   ↓
Table layer (src/table.c)  →  serialize rows
   ↓
Storage / Pager (src/storage.c)  →  read/write 4096-byte pages
   ↓
Database file (database.db)
```

Page 0 of the file is the **catalog** (table names, column schemas, first
data-page pointers). Table data lives in chained pages; each page header holds
a `next_page` pointer and a row count. Rows are serialized: INTs as 4 bytes,
TEXTs as a 2-byte length prefix plus bytes.

## Supported SQL

```sql
CREATE TABLE users (id INT, name TEXT);
INSERT INTO users VALUES (1, 'Akhil');
SELECT * FROM users;
SELECT * FROM users WHERE id = 2;
UPDATE users SET name = 'Rahul' WHERE id = 1;
DELETE FROM users WHERE id = 2;
```

Meta commands: `.exit`, `.quit`, `.help`

## Build

```bash
make
```

Compiles with `gcc -std=c11 -Wall -Wextra -Wpedantic -g`.

## Run

```bash
./mydb             # uses database.db
./mydb mydata.db   # custom file
```

## Tests

```bash
make test
```

Runs the integration suite (CRUD, WHERE, errors, multiple tables, 100-row
page handling, and the restart-persistence test).

## Limitations

- SQL subset only (equality WHERE, no AND/OR, no joins, no aggregates)
- INT and TEXT column types only
- Reads are full-chain scans; no index yet (B-Tree is the next milestone)
- No transactions, WAL, or concurrency
- UPDATE/DELETE rewrite the table's page chain (simple but not in-place)

## Future Improvements

B-Tree index on integer keys, buffer pool, WAL + transactions, joins,
a cost-based query optimizer, concurrency.
