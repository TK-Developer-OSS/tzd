#!/bin/bash
# libd (task #83) tests: programs built with `tzd --libd` (musl under
# cc1tzd, static, no host libc).  ok_*: exit 0; trap_*: stopped by a
# bounds/allocator trap (exit 134 with a "tzd:"/"libd" message).
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
B=$R/work/libd/tests; mkdir -p "$B"
pass=0; fail=0
for c in "$T"/t/*.c; do
  n=$(basename "$c" .c)
  if ! "$R/bin/tzd" --libd -O2 "$c" -o "$B/$n" 2>"$B/$n.cc"; then
    echo "FAIL $n (compile)"; head -3 "$B/$n.cc"; fail=$((fail+1)); continue
  fi
  # A test that does not end is a failure (rc 124).
  out=$(timeout -k 5 120 "$B/$n" a b 2>&1); rc=$?
  case $n in
    ok_*) ok=$([ $rc -eq 0 ] && echo 1) ;;
    trap_*) ok=$([ $rc -eq 134 ] && echo "$out" | grep -q -E 'tzd:|libd|libc2d:' && echo 1) ;;
  esac
  if [ -n "$ok" ]; then pass=$((pass+1)); echo "ok   $n (rc=$rc) $(echo "$out" | head -1 | cut -c1-70)"
  else fail=$((fail+1)); echo "FAIL $n (rc=$rc)"; echo "$out" | head -4; fi
done
echo "pass=$pass fail=$fail"
[ $fail -eq 0 ]
