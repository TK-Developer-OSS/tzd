#!/bin/bash
# Build the guest kernel with TzD (task #42): every 64-bit kernel .c file
# through cc1tzd in kernel mode (tests/kernel/tzd-cc.sh), linked with the
# kernel runtime kc2d (tests/kernel/kc2d/).
#   tests/kernel/build_tzd.sh       -> work/linux/build-tzdk/arch/x86/boot/bzImage
# The kernel source is not changed for the runtime: kc2d is compiled with
# the kernel's own flags and added to the link as one more library
# (KBUILD_VMLINUX_LIBS).  The build log keeps its last 2 MB (disk rule,
# TK 2026-11-12).
set -e
V=${KVER:-6.12.84}
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
W=$R/work/linux; G=$R/work/build-c/gcc; S=$W/sysroot
B=$W/${TZDK:-build-tzdk}; L=$B.log
[ -d "$W/linux-$V" ] || { echo "no kernel source: run tests/kernel/build_kernel.sh"; exit 1; }
sh "$T/apply_patches.sh" "$W/linux-$V"
cd "$W/linux-$V"
# Kbuild does not notice a new cc1tzd or native.list (same command
# line): start over
# (keeping .config) when its checksum changed.
# TZD_MAKEFLAGS=-k collects every compile error in one run.
# TZD_REUSE=1 keeps the objects anyway (while chasing boot problems: remove
# the objects a compiler change affects by hand; not for a final build).
sum=$(cat "$G/cc1tzd" "$T/native.list" | md5sum | cut -d' ' -f1)
if [ -z "$TZD_REUSE" ] && [ -d "$B" ] && [ "$(cat "$B/.tzd-cc1tzd" 2>/dev/null)" != "$sum" ]; then
  [ -f "$B/.config" ] && cp "$B/.config" "$W/.config-tzdk"
  rm -rf "$B"; mkdir -p "$B"
  [ -f "$W/.config-tzdk" ] && mv "$W/.config-tzdk" "$B/.config"
fi
mkdir -p "$B"; echo "$sum" >"$B/.tzd-cc1tzd"
CC="$T/tzd-cc.sh"
HF=(HOSTCFLAGS="-I$S/usr/include" HOSTLDFLAGS="-L$S/usr/lib/x86_64-linux-gnu")
# Kernel stacks 1 MiB (TK 2026-11-14; patches/0003-tzd-stack-order.patch,
# while TzD frames are large): seen by C, assembly and the linker script.
HF+=(KCPPFLAGS="-DTZD_STACK_ORDER=6")
if [ ! -f "$B/.config" ]; then
  make O="$B" CC="$CC" tinyconfig >/dev/null
  scripts/kconfig/merge_config.sh -O "$B" -m "$B/.config" "$T/minimal.config" $EXTRACFG >/dev/null
  make O="$B" CC="$CC" olddefconfig >/dev/null
fi

# kc2d with the kernel's flags: taken from the command that compiled
# lib/ctype.c (plain kernel flags, no per-file extras), with plain GCC
# instead of cc1tzd.
make O="$B" CC="$CC" "${HF[@]}" lib/ctype.o >"$L" 2>&1 || { tail -c 4000 "$L"; exit 1; }
python3 -I - "$B/lib/.ctype.o.cmd" "$B/kc2d.args" <<'PY'
import shlex, sys
line = open(sys.argv[1]).readline().split(":=", 1)[1]
a = shlex.split(line)[1:]          # drop the compiler
out, skip = [], False
for x in a:
    if skip: skip = False; continue
    if x == "-o": skip = True; continue
    if x.startswith("-Wp,") or x.endswith("/lib/ctype.c") or "MODNAME" in x: continue
    out.append(x)
open(sys.argv[2], "w").write("\n".join(out + ["-DKBUILD_MODNAME=\"kc2d\"", "-D__KBUILD_MODNAME=kmod_kc2d"]) + "\n")
PY
# -fno-tree-loop-distribute-patterns: GCC must not turn a loop of kc2d
# into a call of strlen/memset/...: the kernel's C functions take records.
# TZD_REACH_LIMIT=N: the most members with an open reach at one time
# (task #143; default 163840 as in user space).  kc2d's ledger is a table
# of fixed size with at least twice as many slots.
RL=()
if [ -n "$TZD_REACH_LIMIT" ]; then
  case $TZD_REACH_LIMIT in *[!0-9]*|0*) echo "TZD_REACH_LIMIT: a number, not '$TZD_REACH_LIMIT'"; exit 1;; esac
  rb=1; while [ $((1 << rb)) -lt $((TZD_REACH_LIMIT * 2)) ]; do rb=$((rb + 1)); done
  RL=(-DKC2D_REACH_LIMIT="${TZD_REACH_LIMIT}UL" -DKC2D_REACH_BITS=$rb)
fi
(cd "$B" && xargs -d '\n' -a kc2d.args "$G/xgcc" -B"$G/" -fno-tree-loop-distribute-patterns "${RL[@]}" \
  -o kc2d.o "$T/kc2d/kc2d.c") >>"$L" 2>&1 \
  || { tail -c 4000 "$L"; exit 1; }
# kc2d.o may use only: data and pointer-free functions named in
# kc2d/kc2d.syms, assembly functions (native.list), the bounds of the
# runtime's own sections.  Anything else stops the build.
bad=$(nm -u "$B/kc2d.o" | awk '{print $2}' | grep -v -E '^__(start|stop)_tzd_' \
  | grep -v -x -F -f <(grep -h -v -E '^(#|$)' "$T/kc2d/kc2d.syms" "$T/native.list") || true)
[ -z "$bad" ] || { echo "kc2d.o uses kernel symbols outside kc2d.syms and native.list:" $bad; exit 1; }
# The lists of the groups (task #139) and the check of the groups from
# inside the kernel (tzd_selftest=N): compiled by cc1tzd in kernel mode
# with the same flags (tzd-kernel.h has the annotations).
for u in tzd_groups tzd_selftest; do
  (cd "$B" && xargs -d '\n' -a kc2d.args "$CC" -o $u.o "$T/kc2d/$u.c") >>"$L" 2>&1 \
    || { tail -c 4000 "$L"; exit 1; }
done
# kc2d.a = the runtime + the sizes of symbols without a TzD definition
# and the stubs of missing.list (tzd_sizes.py; empty until vmlinux.o exists).
# Always from empty: values from an earlier run would be linked into
# vmlinux.o and hide the symbols tzd_sizes.py looks for (undefined ones).
: >"$B/tzd_sizes.S"
pack() {
  "$G/xgcc" -B"$G/" -c -o "$B/tzd_sizes.o" "$B/tzd_sizes.S"
  rm -f "$B/kc2d.a"; ar rcs "$B/kc2d.a" "$B/kc2d.o" "$B/tzd_sizes.o" "$B/tzd_groups.o" "$B/tzd_selftest.o"
}
# kmake <target>: the first two links make only vmlinux (sizes still 0 or
# being measured); only the last one makes bzImage, so the bzImage on disk
# is always a finished kernel (an image booted mid-build trapped on size 0,
# 2026-11-21).
kmake() {
  # shellcheck disable=SC2086
  make O="$B" -j"${TZD_JOBS:-2}" $TZD_MAKEFLAGS CC="$CC" "${HF[@]}" \
       KBUILD_VMLINUX_LIBS="lib/lib.a arch/x86/lib/lib.a $B/kc2d.a" "$1" >>"$L" 2>&1
}
pack
set +e
kmake vmlinux; rc=$?
# Stack frames over CONFIG_FRAME_WARN, kept apart (the relinks below and
# the trim at the end would drop them): "<bytes> <function> <file>".
grep -o "^[^ ]*: In function '[^']*'\|frame size of [0-9]* bytes" "$L" |
  awk '/In function/ {f=$0; next} {n=$4; sub(/: In function /, " ", f); print n, f}' |
  sort -rn | uniq | head -c 200000 >"$L.frames" || true
if [ -f "$B/vmlinux.o" ]; then
  # Two more links: sizes 0 to get the addresses, then the real sizes.
  # Delete vmlinux.o before each pass: CONFIG_X86_KERNEL_IBT=y makes kbuild
  # use `if_changed` for vmlinux.o (command-checksum only); changing kc2d.a
  # content without changing the command line doesn't trigger a rebuild.
  # Deleting the file forces a fresh link that picks up the new kc2d.a.
  vt=$B/init/version-timestamp.o
  python3 -I "$T/tzd_sizes.py" zero "$B/vmlinux.o" "$B/tzd_sizes.S" "$vt" && pack && \
    rm -f "$B/vmlinux.o" "$B/.vmlinux.o.cmd" && kmake vmlinux && \
  python3 -I "$T/tzd_sizes.py" real "$B/vmlinux.o" "$B/vmlinux" "$B/tzd_sizes.S" "$vt" && pack && \
    rm -f "$B/vmlinux.o" "$B/.vmlinux.o.cmd" && kmake bzImage
  rc=$?
fi
set -e
# Every function the assembly defines or calls must be in native.list.
missing=$(comm -23 <("$T/gen_native_list.sh" "$B") <(grep -v '^#' "$T/native.list" | sort -u))
grep -E -B3 -A12 ': error:|undefined reference|internal compiler error|\*\*\*' "$L" | head -c 200000 >"$L.err" || true
tail -c 2000000 "$L" >"$L.t" && mv "$L.t" "$L"
if [ -n "$missing" ]; then
  echo "native.list is missing (regenerate with tests/kernel/gen_native_list.sh):"; echo "$missing"; exit 1
fi
[ $rc = 0 ] || { head -60 "$L.err"; echo "(errors: $L.err)"; exit 1; }
# The search for missing writers (task #144), when the kernel has the
# flow records (TZD_KERNEL_FLOW=1): bin/tzd-flow lists the functions that
# store into the memory of a group and that the group does not name
# (they would stop the kernel when they run), and the build stops when
# the search could not follow a pointer to a group's memory -- a member
# with no type that the group does not state (// @tzd kept=TYPE.FIELD
# group=G in tzd-kernel-groups.h).  The report: $B/tzd-flow.report.
if [ -n "$TZD_KERNEL_FLOW" ] && [ -f "$B/vmlinux.o" ]; then
  # Every C object of the kernel that defines a function has the flow
  # records.  One compiled without TZD_KERNEL_FLOW (an object kept from
  # an earlier build) has none, and the search would miss its functions
  # without a word.
  noflow=$(cd "$B" && { ar t vmlinux.a; ar t lib/lib.a | sed 's|^|lib/|'; ar t arch/x86/lib/lib.a | sed 's|^|arch/x86/lib/|'; } | sort -u |
    while read -r o; do
      c="$(dirname "$o")/.$(basename "$o").cmd"
      [ -f "$o" ] && [ -f "$c" ] || continue
      head -1 "$c" | grep -qE '\.c *(;.*)?$' || continue
      readelf -SW "$o" | grep -q tzd_flow && continue
      [ "$(nm "$o" | grep -c ' [Tt] ')" = 0 ] || echo "$o"
    done)
  if [ -n "$noflow" ]; then
    echo "tzd-flow: these objects have no flow records (compiled without TZD_KERNEL_FLOW=1); remove them and build again:"
    echo "$noflow"; exit 1
  fi
  frc=0
  (ulimit -v 6000000; python3 -I "$R/bin/tzd-flow" --strict --all "$B/vmlinux.o") >"$B/tzd-flow.report" 2>&1 || frc=$?
  head -c 20000 "$B/tzd-flow.report"
  [ $frc = 0 ] || { echo "tzd-flow: the search could not follow, or failed (rc=$frc; $B/tzd-flow.report)"; exit 1; }
fi
echo "kernel: $B/arch/x86/boot/bzImage"
