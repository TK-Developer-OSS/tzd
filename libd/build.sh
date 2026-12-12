#!/bin/bash
# libd (task #83): the C library of the scratch TzD system.  musl 1.2.6
# compiled by cc1tzd as ordinary Managed C (its headers are not system
# headers: every data pointer is managed, there is no host boundary),
# on libc2d's core (bounds table, wipe, trap, allocator) and libd's
# run-time roots (rt/libd_rt.c).
#
#   libd/build.sh            -> work/libd/lib/libd.a (+ the list of musl
#                               sources that do not compile yet)
#   libd/build.sh --retry    recompile only the musl sources that failed
#                            last time and those named in LIBD_ALSO (a
#                            header change still needs a full build)
#
# The musl tree is work/libd/musl: the release tarball + libd/musl.patch
# (made from that tree's git history with libd/export-patch.sh).
set -e
L=$(cd "$(dirname "$0")" && pwd); R=$L/..
W=$R/work/libd; M=$W/musl; O=$W/obj; LIB=$W/lib
G=$R/work/build-c/gcc; CC="$G/xgcc -B$G/"
JOBS=${TZD_JOBS:-2}

if [ ! -d "$M" ]; then
  T=$R/work/musl/musl-1.2.6.tar.gz
  [ -f "$T" ] || { echo "missing $T"; exit 1; }
  echo "1adad96eddb3a2eb0cacb3e363b0046568925fcdd75cf8b0503f2139df1f693d64730779ca0ce8131b7624ab2d37f4247bb1d3393c523de6e30d2b1d7732555c  $T" | sha512sum -c --quiet
  mkdir -p "$W"; tar xzf "$T" -C "$W"; mv "$W/musl-1.2.6" "$M"
  (cd "$M" && CC="$CC" ./configure --target=x86_64 --disable-shared >/dev/null &&
   make obj/include/bits/alltypes.h obj/include/bits/syscall.h \
        obj/src/internal/version.h AR=ar RANLIB=ranlib >/dev/null &&
   patch -p1 -s <"$L/musl.patch")
fi

# Linux UAPI headers (linux/*.h, asm/*.h: what Alpine ships as
# linux-headers) from the kernel the system boots, into work/libd/kernel.
K=$W/kernel; KV=${KVER:-6.12.84}
if [ ! -f "$K/include/linux/types.h" ]; then
  make -s -C "$R/work/linux/linux-$KV" O="$W/kernel-build" ARCH=x86_64 \
       INSTALL_HDR_PATH="$K" headers_install
  rm -rf "$W/kernel-build"
fi

RETRY=0; [ "$1" = "--retry" ] && [ -f "$O/musl.result" ] && RETRY=1
if [ $RETRY = 0 ]; then rm -rf "$O" "$LIB"; fi
mkdir -p "$O/musl" "$O/core" "$O/names" "$LIB"

# ---- musl, compiled by cc1tzd ----
# Left out: complex (no _Complex in cc1tzd yet), the dynamic linker,
# mallocng (libc2d's allocator is the heap), the vDSO, memcpy/memmove/
# memset (libc2d's carry the bounds of the pointers they move), qsort
# (the same), thread cancellation (needs the asm syscall entry), __clone
# and __unmapself (libd/rt/libd_rt.c has them).
cd "$M"
find src -mindepth 2 -maxdepth 2 -name '*.c' \
  | grep -v -E '^src/(complex|ldso|malloc)/' \
  | grep -v -E '^src/internal/vdso\.c$' \
  | grep -v -E '^src/string/(memcpy|memmove|memset)\.c$' \
  | grep -v -E '^src/stdlib/(qsort|qsort_nr)\.c$' \
  | grep -v -E '^src/thread/pthread_cancel\.c$' \
  | grep -v -E '^src/thread/(clone|__unmapself)\.c$' \
  | grep -v -E '^src/signal/restore\.c$' \
  | grep -v -E '^src/setjmp/(setjmp|longjmp)\.c$|^src/signal/(sigsetjmp|siglongjmp|sigsetjmp_tail)\.c$' \
  | sort >"$O/musl.all"
if [ $RETRY = 1 ]; then
  # also every source edited since its object was made
  { grep '^FAIL' "$O/musl.result" | sed 's/^FAIL //'; for f in ${LIBD_ALSO:-}; do echo "$f"; done
    while read -r f; do o=$O/musl/$(echo "${f#src/}" | tr / _).o
      [ -f "$o" ] && [ ! "$f" -nt "$o" ] || echo "$f"; done <"$O/musl.all"; } \
    | sort -u | grep -x -F -f "$O/musl.all" >"$O/musl.files" || true
  grep -v -x -F -f <(sed 's/^/FAIL /; p; s/^FAIL /OK /' "$O/musl.all") "$O/musl.result" \
    | sed 's/^[A-Z]* //' | while read -r f; do rm -f "$O/musl/$(echo "${f#src/}" | tr / _).o"; done
  grep "^OK" "$O/musl.result" | grep -v -x -F -f <(sed "s/^/OK /" "$O/musl.files") \
    | grep -x -F -f <(sed "s/^/OK /" "$O/musl.all") >"$O/musl.keep" || true
else
  cp "$O/musl.all" "$O/musl.files"; : >"$O/musl.keep"
fi
export R M O
mcc() {
  f=$1; o=$O/musl/$(echo "${f#src/}" | tr / _).o
  # musl's word-at-a-time string code (under __GNUC__) reads whole words
  # past a string's end; under bounds that is an out-of-bounds read, so
  # these files take their portable byte loops.
  x=; case $f in src/string/*|src/multibyte/mbsrtowcs.c) x=-U__GNUC__ ;; esac
  # The glue only forwards (memcpy -> tzd_memcpy, ...): compiled like the
  # runtime's functions it forwards to.
  case $f in src/tzd/glue.c) x="$x -ftzd-delegate-unit" ;; esac
  # The system-call helpers compiled into this file (tzd_sys.h) work for
  # its functions: they get those names (libd/names-sys.txt, made by
  # libd/gen-names-sys.py; task #124).
  u=$(echo "${f#src/}" | tr / _)
  if grep -q "^$u " "$R/libd/names-sys.txt" 2>/dev/null; then
    awk -v u="$u" '$1 == u { print "// @tzd function=" $2 " group=" $3 }' \
      "$R/libd/names-sys.txt" >"$O/names/$u.h"
    x="$x -include $O/names/$u.h"
  fi
  # -ftzd-export-names: a public function of libd can be named in a
  # program's writer=/onetime= list (task #120); the functions below it
  # have their names from libd/gen-names.py.
  "$R/bin/tzd" --host -c -o "$o" $x -ftzd-export-names -include "$R/libd/tzd-libd.h" -std=c99 -nostdinc -ffreestanding \
    -fno-stack-protector -fno-tree-loop-distribute-patterns -O2 -w \
    -D_XOPEN_SOURCE=700 -Iarch/x86_64 -Iarch/generic -Iobj/src/internal \
    -Isrc/include -Isrc/internal -Iobj/include -Iinclude "$f" \
    >"$o.log" 2>&1 && { rm -f "$o.log"; echo "OK $f"; } || { rm -f "$o"; echo "FAIL $f"; }
}
export -f mcc
{ cat "$O/musl.keep"; xargs -P "$JOBS" -n 1 bash -c 'mcc "$0"' <"$O/musl.files"; } | sort >"$O/musl.result.new"
mv "$O/musl.result.new" "$O/musl.result"
grep '^FAIL' "$O/musl.result" | sed 's/^FAIL //' >"$LIB/not-compiled.txt" || true

# ---- libc2d core (hand-lowered C) + libd run-time roots ----
CORE="pointer shadow stdlib regs fnabi group reach names hold mpx sys raw argblock"
for c in $CORE; do
  $CC -O2 -Wall -I"$R/libc2d/include" -nostdinc -ffreestanding -fno-stack-protector \
      -fno-omit-frame-pointer -DTZD_LIBD -c "$R/libc2d/src/$c.c" -o "$O/core/$c.o"
done
$CC -O2 -Wall -I"$R/libc2d/include" -nostdinc -ffreestanding -fno-stack-protector \
    -fno-omit-frame-pointer -c "$L/rt/libd_rt.c" -o "$O/core/libd_rt.o"
$CC -c "$L/rt/setjmp.S" -o "$O/core/setjmp.o"
# libc2d's Managed C memcpy/memmove/memset/qsort (they move bounds).  Not
# its string.c: libd has its own string functions, and one name is one
# function's (task #120).
for t in mem qsort ctype; do
  "$R/bin/tzd" --host -ftzd-delegate-unit -include "$L/names-forward.h" -O2 -nostdinc -isystem "$R/libc2d/tzd/sys" \
    -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector \
    -c "$R/libc2d/tzd/$t.c" -o "$O/core/tzd_$t.o"
done

rm -f "$LIB/libd.a"
# The core objects by name: an object left from an earlier build's list
# is not taken.
core=; for c in $CORE libd_rt setjmp tzd_mem tzd_qsort tzd_ctype; do core="$core $O/core/$c.o"; done
ar rcs "$LIB/libd.a" "$O"/musl/*.o $core
echo "musl: $(grep -c '^OK' "$O/musl.result") compiled, $(grep -c '^FAIL' "$O/musl.result") not yet (lib/not-compiled.txt)"
ls -la "$LIB/libd.a"
