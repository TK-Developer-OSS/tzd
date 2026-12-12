#!/bin/bash
# libd (task #43/#83) triage: compile every generic C source of musl with
# cc1tzd (no host headers: musl's own headers, every data pointer managed)
# and collect the compile errors by kind.  Arch .s files are not used: each
# has a generic C counterpart, and the few that are real assembly
# (setjmp, clone, sigreturn, thread area, syscall_cp, vfork) are the
# native boundary, handled separately.
#   tests/libd/triage.sh [dir...]     default: every src/* dir but ldso
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
M=${MUSL:-$R/work/musl/musl-1.2.6}; O=${TRIAGE_OUT:-$R/work/musl/triage}
[ -f "$M/obj/include/bits/alltypes.h" ] || { echo "run the GCC musl build first"; exit 1; }
rm -rf "$O"; mkdir -p "$O"
cd "$M"
dirs=("$@"); [ ${#dirs[@]} -eq 0 ] && dirs=($(ls src | grep -v -E '^(ldso|include|internal)$') internal)
find "${dirs[@]/#/src/}" -maxdepth 1 -name '*.c' | sort >"$O/files"
export R M O
compile() {
  f=$1; log=$O/$(echo "$f" | tr / _).log
  "$R/bin/tzd" --host -c -o /dev/null -std=c99 -nostdinc -ffreestanding \
    -fno-stack-protector -fno-tree-loop-distribute-patterns -w \
    -D_XOPEN_SOURCE=700 -Iarch/x86_64 -Iarch/generic -Iobj/src/internal \
    -Isrc/include -Isrc/internal -Iobj/include -Iinclude "$f" >"$log" 2>&1 \
    && { echo "OK $f"; rm -f "$log"; } || echo "FAIL $f"
}
export -f compile
xargs -P "${TZD_JOBS:-2}" -n 1 bash -c 'compile "$0"' <"$O/files" | sort >"$O/result"
echo "files: $(wc -l <"$O/files")  ok: $(grep -c '^OK' "$O/result")  fail: $(grep -c '^FAIL' "$O/result")"
cat "$O"/*.log 2>/dev/null | grep -E 'error:|internal compiler error' \
  | sed -E 's/^[^ ]+ error: //; s/'"'"'[^'"'"']*'"'"'/Q/g; s/"[^"]*"/Q/g' | sort | uniq -c | sort -rn >"$O/kinds"
head -40 "$O/kinds"
