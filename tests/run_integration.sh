#!/bin/bash
# Integration tests: programs that combine several TzD checks, kept as a
# tool for finding what TzD lacks: the code is kept as written, and what
# fails is recorded, not edited away.  Each
# tests/integration/*.c lists its runs in `tzd-case: NAME WANT [gap] FLAGS...`
# lines; WANT is 0, 134 (stopped in tzd_trap) or err (compile error).
# A case marked `gap` is a known gap: GAP while unmet (not a failure),
# FIXED once met (drop the mark).  Extra arguments go to the compiler.
cd "$(dirname "$0")/integration" || exit 1
TZD=../../bin/tzd
OUT=${TMPDIR:-/tmp}/tzd-integration.$$
mkdir -p "$OUT"
pass=0 fail=0 gap=0 fixed=0
for src in *.c; do
  [ -e "$src" ] || continue
  base=${src%.c}
  while read -r name want rest; do
    flags=$rest known=
    case $rest in gap*) known=1 flags=${rest#gap} ;; esac
    id=$base/$name exe=$OUT/$base.$name
    # shellcheck disable=SC2086
    if $TZD "$@" $flags "$src" -o "$exe" 2>"$exe.err"; then
      if [ "$want" = err ]; then got=compiled; else
        "$exe" >"$exe.out" 2>&1; got=$?
      fi
    else
      got=err
    fi
    if [ "$got" = "$want" ]; then
      if [ -n "$known" ]; then
        echo "FIXED $id (got $got; drop the gap mark)"; fixed=$((fixed+1))
      else
        echo "ok    $id ($got)"; pass=$((pass+1))
      fi
    elif [ -n "$known" ]; then
      echo "GAP   $id (got $got, want $want)"
      # every distinct reason, so one gap does not hide another
      grep -h -e ' error: ' -e '^tzd:' "$exe.err" "$exe.out" 2>/dev/null |
        sed 's/^[^ ]* error: //' | sort | uniq -c | sed 's/^/      /' | cut -c1-120
      gap=$((gap+1))
    else
      echo "FAIL  $id (got $got, want $want)"
      sed 's/^/    /' "$exe.err" "$exe.out" 2>/dev/null | head -20; fail=$((fail+1))
    fi
  done < <(sed -n 's/^ *tzd-case: *//p' "$src")
done
rm -rf "$OUT"
echo "pass=$pass fail=$fail gap=$gap fixed=$fixed"
[ $fail = 0 ]
