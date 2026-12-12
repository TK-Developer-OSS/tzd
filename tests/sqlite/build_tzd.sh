#!/bin/bash
# SQLite 3.54.1 built with TzD against libd (task #92; MariaDB's place in
# TzOS, TK 2026-12-05).  The amalgamation (sqlite3.c) and the shell, static.
#   tests/sqlite/build_tzd.sh   -> work/sqlite/tzd-libd/{sqlite3,libsqlite3.a,sqlite3.h}
# SQLITE_OPT=-O0 for a quick build while finding run-time traps.
# The tarball is checked against sqlite.org's SHA3-256.
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
W=$R/work/sqlite; TGZ=$R/work/dist/sqlite-autoconf-3540100.tar.gz; B=$W/tzd-libd
python3 -I - "$TGZ" <<'PY'
import hashlib,sys
h=hashlib.sha3_256(open(sys.argv[1],'rb').read()).hexdigest()
sys.exit(0 if h=='b6ced585c750916b1052667239a12c25a7ff34e7f06e1e6e01ecb0427657d9c4' else 'sqlite: SHA3-256 mismatch')
PY
rm -rf "$B"; mkdir -p "$B"; tar xzf "$TGZ" -C "$B" --strip-components=1; cd "$B"
for pp in "$T"/patches/*.patch; do patch -p1 -s <"$pp"; done
CC="$R/bin/tzd --libd -include $T/tzd-sqlite.h"
# Threads on (libd has them), no extension loading (dlopen), no readline.
DEFS="-DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_ENABLE_FTS5 -DSQLITE_ENABLE_JSON1 -DSQLITE_ENABLE_RTREE -DSQLITE_ENABLE_MATH_FUNCTIONS"
$CC ${SQLITE_OPT:--O2} $DEFS -c sqlite3.c -o sqlite3.o >build.log 2>&1 || { grep -E "error|sorry|trap" build.log | head -30; exit 1; }
ar rcs libsqlite3.a sqlite3.o
$CC ${SQLITE_OPT:--O2} $DEFS -static shell.c sqlite3.o -o sqlite3 >>build.log 2>&1 || { grep -E "error|undefined" build.log | head -30; exit 1; }
echo "sqlite: $B/sqlite3"
