#!/bin/bash
# One group has one list of names in the whole program (task #116), and a
# name in a list is unique (task #120): units that break this do not link
# (bin/tzd), and a program linked past the driver stops at start-up
# (libc2d reach.c, names.c).  The limit of open members is set at link
# time (task #122).
R=$(cd "$(dirname "$0")/.." && pwd); T=$R/bin/tzd; S=$R/tests/groups_link
O=$(mktemp -d); trap 'rm -rf "$O"' EXIT; pass=0; fail=0
ok() { if [ "$2" = "$3" ]; then echo "ok   $1"; pass=$((pass+1)); else echo "FAIL $1 (got $2, want $3)"; fail=$((fail+1)); fi; }
for f in a b b2 c c2 d d2 lim; do "$T" -c "$S/$f.c" -o "$O/$f.o" || exit 1; done
"$T" "$O/a.o" "$O/b.o" -o "$O/bad" 2>"$O/bad.err"; ok "units that disagree do not link" $? 1
[ -f "$O/bad" ]; ok "no program is left behind" $? 1
"$T" "$O/a.o" "$O/b2.o" -o "$O/good" 2>/dev/null; ok "units that agree link" $? 0
"$O/good"; ok "and run" $? 0
G=${TZD_GCC:-$R/work/build-c/gcc}
"$G/xgcc" -B"$G/" "$O/a.o" "$O/b.o" -o "$O/bad2" -Wl,-u,__tzd_main "$R/libc2d/build/libc2d.a" 2>/dev/null
"$O/bad2" 2>"$O/bad2.err"; ok "linked past the driver: stops at start-up" $? 134
"$T" "$O/c.o" "$O/c2.o" -o "$O/two" 2>"$O/two.err"; ok "a listed name of two functions does not link" $? 1
grep -q "the name load .* is not unique" "$O/two.err"; ok "and the message names it" $? 0
[ -f "$O/two" ]; ok "no program is left behind" $? 1
"$G/xgcc" -B"$G/" "$O/c.o" "$O/c2.o" -o "$O/two2" -Wl,-u,__tzd_main "$R/libc2d/build/libc2d.a" 2>/dev/null
"$O/two2" 2>"$O/two2.err"; ok "linked past the driver: stops at start-up" $? 134
"$T" "$O/d.o" "$O/d2.o" -o "$O/hd" 2>/dev/null; ok "a header's function, its path spelled two ways: one function, links" $? 0
"$O/hd"; ok "and runs" $? 0
"$T" "$O/lim.o" -o "$O/lim" && "$O/lim"; ok "eight open members: within the default limit" $? 0
"$T" --reach-limit=4 "$O/lim.o" -o "$O/lim4" && "$O/lim4" 2>"$O/lim4.err"; ok "--reach-limit=4: the fifth stops" $? 134
"$T" --reach-limit=x "$O/lim.o" -o "$O/limx" 2>/dev/null; ok "--reach-limit takes a number" $? 1
echo "pass=$pass fail=$fail"; [ $fail = 0 ]
