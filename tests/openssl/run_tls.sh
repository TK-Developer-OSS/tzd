#!/bin/bash
# A TLS 1.3 handshake + ping/pong over an in-memory BIO pair with the
# TzD-compiled libssl and libcrypto (task #59/#61).  Same minimal pure-C
# configuration as run_hmac.sh (no-asm etc.), so every object is compiled by
# cc1tzd with bounds checks live.  The SNI and message callbacks go through
# SSL_CTX_callback_ctrl's void(*)(void) and back with __tzd_fncast
# (patches/0003), so the #22 contract check runs on a real path.
#   tests/openssl/run_tls.sh [-f]      -f: force a rebuild of the libraries
#   OSSL_LIBC=libd tests/openssl/run_tls.sh   the libd build (task #83:
#     threads, sockets and datagrams on, no-asm no-dso no-engine)
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
W=$R/work/openssl/tzd; MODE=--host; OPTS="no-threads no-dso no-engine no-sock no-dgram no-ui-console no-http no-asm"
if [ "${OSSL_LIBC:-}" = libd ]; then
  W=$R/work/openssl/tzd-libd; MODE=--libd; OPTS="no-asm no-dso no-engine"
fi
LC=$W/libcrypto.a; LS=$W/libssl.a
if [ ! -f "$LS" ] || [ ! -f "$LC" ] || [ "$1" = "-f" ]; then
  echo "building minimal no-asm TzD libssl + libcrypto (this recompiles all of it)..."
  OSSL_EXTRA="$OPTS" bash "$T/build_tzd.sh" >/dev/null || true
  [ -f "$LS" ] && [ -f "$LC" ] || { echo "library build failed (see $W/make-tzd.log)"; exit 1; }
fi
B=$W/tls; mkdir -p "$B"
# Any truly-undefined __tzd_size (an array defined in assembly; none with
# no-asm) gets a stub at its real byte size, as in run_hmac.sh.
nm "$LS" "$LC" 2>/dev/null | grep -E ' [TtDdRrVvWw] __tzd_size\.' | sed 's/.*__tzd_size\.//' | sort -u >"$B/def"
nm "$LS" "$LC" 2>/dev/null | grep ' U __tzd_size\.' | sed 's/.*__tzd_size\.//' | sort -u >"$B/ref"
comm -23 "$B/ref" "$B/def" >"$B/undef"
SZ=""
if [ -s "$B/undef" ]; then
  { echo ".section .rodata"; echo ".align 8"; } >"$B/sz.s"
  while read -r nmn; do
    hs=$(nm -S --defined-only "$LS" "$LC" 2>/dev/null | awk -v x="$nmn" '$4==x&&$2~/^[0-9a-f]+$/{print $2;exit}')
    [ -z "$hs" ] && d=64 || d=$((16#$hs))
    printf '.globl __tzd_size.%s\n__tzd_size.%s:\n    .quad %d\n' "$nmn" "$nmn" "$d" >>"$B/sz.s"
  done <"$B/undef"
  "$R/work/build-c/gcc/xgcc" -B"$R/work/build-c/gcc/" -c -o "$B/sz.o" "$B/sz.s"
  SZ="$B/sz.o"
fi
"$R/bin/tzd" $MODE -O2 -include "$T/tzd-openssl.h" -I "$W/include" \
  -o "$B/tls" "$T/tls_test.c" -Wl,--whole-archive "$LS" "$LC" -Wl,--no-whole-archive $SZ
out=$("$B/tls" 2>&1) && rc=0 || rc=$?
echo "$out"
[ $rc -eq 0 ] || { echo "TLS FAILED (rc=$rc)"; exit 1; }
# The libd build has threads and sockets: also several connections at
# once, in threads, over socketpairs.
if [ "$MODE" = --libd ]; then
  "$R/bin/tzd" $MODE -O2 -include "$T/tzd-openssl.h" -I "$W/include" \
    -o "$B/tls_mt" "$T/tls_mt_test.c" -Wl,--whole-archive "$LS" "$LC" -Wl,--no-whole-archive $SZ
  out=$(timeout 300 "$B/tls_mt" 2>&1) && rc=0 || rc=$?
  echo "$out"
  [ $rc -eq 0 ] || { echo "TLS FAILED (threads, rc=$rc)"; exit 1; }
fi
echo "TLS OK"
