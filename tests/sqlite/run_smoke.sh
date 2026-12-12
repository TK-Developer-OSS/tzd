#!/bin/bash
# SQLite smoke test (task #92): runs smoke.sql on a fresh file database with
# the TzD build and compares the output with smoke.expected.
T=$(cd "$(dirname "$0")" && pwd); Q=${SQLITE:-$T/../../work/sqlite/tzd-libd/sqlite3}
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
"$Q" "$D/t.db" <"$T/smoke.sql" >"$D/out" 2>&1; rc=$?
if [ $rc = 0 ] && diff -u "$T/smoke.expected" "$D/out"; then echo "sqlite smoke: OK"; else echo "sqlite smoke: FAILED (rc=$rc)"; exit 1; fi
# Virtual tables, FTS5 and the shell's query-plan output (task #119): the
# paths that go back from a member to its object.  No TzD stop.
"$Q" "$D/v.db" <"$T/vtab.sql" >"$D/vout" 2>&1
if grep -a -q "tzd:" "$D/vout"; then grep -a -m1 -A2 "tzd:" "$D/vout"; echo "sqlite vtab: FAILED"; exit 1; else echo "sqlite vtab: OK"; fi
