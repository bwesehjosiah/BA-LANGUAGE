#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-sql-test"
DB="${TMPDIR:-/tmp}/bal-sql-test.db"
SRC="${TMPDIR:-/tmp}/bal-sql-test.bal"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
rm -f "$DB"
cat > "$SRC" <<BAL
let db = sql_open("sqlite", "$DB")
sql_exec(db, "CREATE TABLE samples (label TEXT, score REAL)")
sql_exec(db, "INSERT INTO samples VALUES ('cat', 0.95)")
sql_exec(db, "INSERT INTO samples VALUES ('dog', 0.87)")
let rows = sql_query(db, "SELECT label, score FROM samples ORDER BY label")
show(get(rows[0], "label"))
show(get(rows[1], "score"))
sql_close(db)
show("SQL test passed")
BAL
out="$("$TMP" "$SRC" 2>"$TMP.err")"
printf '%s\n' "$out" | grep -qx "cat"
printf '%s\n' "$out" | grep -qx "0.87"
printf '%s\n' "$out" | grep -qx "SQL test passed"
test ! -s "$TMP.err"
cat > "$SRC" <<'BAL'
let db = sql_open("sqlite", ":memory:")
sql_query(db, "SELECT * FROM missing_table")
BAL
if "$TMP" "$SRC" >"$TMP.out" 2>"$TMP.err"; then
    echo "Expected invalid SQL query to fail." >&2
    exit 1
fi
grep -q "sql_query()" "$TMP.err"
rm -f "$DB" "$TMP" "$TMP.err" "$TMP.out" "$SRC"
echo "BAL SQLite SQL tests passed."
