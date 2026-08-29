#!/usr/bin/env bash
# Integration tests: pipes SQL into the real binary, checks output.
set -u
SRC_BIN=${1:-./mydb}
DB=${2:-/tmp/mydb_test.db}
PASS=0
FAIL=0

# Copy binary to /tmp so it is executable (workspace may be noexec)
BIN=/tmp/mydb_test_bin
cp "$SRC_BIN" "$BIN"
chmod +x "$BIN"

rm -f "$DB"

expect() {
    local name="$1"
    local expected="$2"
    local input="$3"
    local out
    out=$(printf '%s\n' "$input" | "$BIN" "$DB" 2>&1)
    if echo "$out" | grep -qF "$expected"; then
        echo "PASS: $name"
        PASS=$((PASS + 1))
    else
        echo "FAIL: $name"
        echo "  expected to find: $expected"
        echo "  got: $out"
        FAIL=$((FAIL + 1))
    fi
}

expect_not() {
    local name="$1"
    local forbidden="$2"
    local input="$3"
    local out
    out=$(printf '%s\n' "$input" | "$BIN" "$DB" 2>&1)
    if echo "$out" | grep -qF "$forbidden"; then
        echo "FAIL: $name (found forbidden output: $forbidden)"
        FAIL=$((FAIL + 1))
    else
        echo "PASS: $name"
        PASS=$((PASS + 1))
    fi
}

# 1. CREATE TABLE
expect "create table" "Table 'users' created." \
"CREATE TABLE users (id INT, name TEXT);"

# 1b. duplicate table
expect "duplicate table error" "already exists" \
"CREATE TABLE users (id INT, name TEXT);"

# 2. INSERT multiple rows
expect "insert row 1" "1 row inserted" \
"CREATE TABLE t1 (id INT, name TEXT);
INSERT INTO t1 VALUES (1, 'Akhil');
INSERT INTO t1 VALUES (2, 'Rahul');"

# 3. SELECT all
expect "select all" "Akhil" \
"INSERT INTO t1 VALUES (3, 'Kiran');
SELECT * FROM t1;"

# 4. SELECT WHERE
expect "select where" "2 | Rahul" \
"SELECT * FROM t1 WHERE id = 2;"

# 5. UPDATE
expect "update" "1 row" \
"UPDATE t1 SET name = 'Kiran2' WHERE id = 1;
SELECT * FROM t1 WHERE id = 1;"
expect_not "update took effect" "1 | Akhil" \
"SELECT * FROM t1 WHERE id = 1;"

# 6. DELETE
expect "delete" "1 row" \
"DELETE FROM t1 WHERE id = 2;
SELECT * FROM t1;"
expect_not "delete took effect" "Rahul" \
"SELECT * FROM t1;"

# 7. Invalid SQL
expect "invalid sql error" "Syntax error" \
"SELECT FROM WHERE;"
expect "unknown table error" "does not exist" \
"SELECT * FROM nosuchtable;"
expect "unknown column error" "Unknown column" \
"SELECT * FROM t1 WHERE bogus = 1;"

# 8. Multiple tables
expect "multiple tables" "10 | Eng" \
"CREATE TABLE dept (id INT, name TEXT);
INSERT INTO dept VALUES (10, 'Eng');
SELECT * FROM dept;"

# 9. PERSISTENCE: insert in one session, read in a fresh session
rm -f "$DB"
printf "CREATE TABLE persist (id INT, name TEXT);\nINSERT INTO persist VALUES (42, 'survivor');\n.exit\n" | "$BIN" "$DB" > /dev/null
out=$(printf "SELECT * FROM persist;\n.exit\n" | "$BIN" "$DB" 2>&1)
if echo "$out" | grep -qF "42 | survivor"; then
    echo "PASS: persistence across restart"
    PASS=$((PASS + 1))
else
    echo "FAIL: persistence across restart"
    echo "  got: $out"
    FAIL=$((FAIL + 1))
fi

# 10. Many rows (forces multi-row page serialization)
rm -f "$DB"
{
  echo "CREATE TABLE many (id INT, name TEXT);"
  for i in $(seq 1 100); do
    echo "INSERT INTO many VALUES ($i, 'name$i');"
  done
  echo "SELECT * FROM many;"
} | "$BIN" "$DB" > /dev/null
count=$(printf "SELECT * FROM many WHERE id = 100;\n" | "$BIN" "$DB" 2>&1 | grep -c "100 | name100")
if [ "$count" -ge 1 ]; then
    echo "PASS: 100 rows insert/select"
    PASS=$((PASS + 1))
else
    echo "FAIL: 100 rows insert/select"
    FAIL=$((FAIL + 1))
fi

echo "----------------------------------------"
echo "$PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ] || exit 1
