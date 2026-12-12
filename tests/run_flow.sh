#!/bin/bash
# The search for the functions a group's pointers reach (task #124):
# tests/flow is compiled as two files and bin/tzd-flow reads the program.
cd "$(dirname "$0")/flow" || exit 1
T=../../bin; O=${TMPDIR:-/tmp}/tzd-flow.$$; mkdir -p "$O"
pass=0; fail=0
ok() { if "$@" >/dev/null 2>&1; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: $*"; fi; }
$T/tzd -O2 -w -c a.c -o "$O/a.o" 2>"$O/a.err" && $T/tzd -O2 -w -c b.c -o "$O/b.o" 2>"$O/b.err" \
  && $T/tzd -w "$O/a.o" "$O/b.o" -o "$O/prog" 2>"$O/link.err" || { echo "FAIL: build"; cat "$O"/*.err | head; exit 1; }
$T/tzd-flow --why "$O/prog" >"$O/out" 2>&1
listed() { grep -q "group names: $1 (.*) may reach past a member and is not named" "$O/out"; }
for f in put_at first_saved first_global show_upper main logv member_user peek_impl puts; do ok listed $f; done
notlisted() { ! grep -q "group names: $1 (" "$O/out"; }
for f in rec_fill unrelated keep call_show take memcpy same via plain_user free inside; do ok notlisted $f; done
# The cast back in a writer: what it passes on is the struct's pointer.
listed2() { grep -q "group obj: $1 (.*) may reach past a member and is not named" "$O/out"; }
ok listed2 obj_peek
ok test -z "$(grep "group obj: obj_helper (" "$O/out")"
ok test -z "$(grep "group obj: obj_use (" "$O/out")"
# __builtin_memcpy written in the program is a call of memcpy.
ok listed2 tzd_memcpy
# Every function called is searched: nothing is lost.
ok test -z "$(grep "cannot follow" "$O/out")"
ok test -z "$($T/tzd-flow --unsearched "$O/prog")"
# The same from the objects, before linking.
$T/tzd-flow "$O/a.o" "$O/b.o" >"$O/out2" 2>&1
ok grep -q "group names: put_at (b.c:[0-9]*) may reach past" "$O/out2"
# Where the search cannot follow, the link fails (the host's fputs and
# write are not compiled by cc1tzd); naming them in the group states it.
nolink() { ! "$@" >"$O/host.err" 2>&1 && [ ! -e "$O/host" ] && grep -q "cannot follow: the pointer is passed to fputs" "$O/host.err"; }
ok nolink $T/tzd --host -O2 -w host.c -o "$O/host"
ok $T/tzd --host -O2 -w host_named.c -o "$O/host"
# TZD_FLOW=list: the same is listed and the program is linked.
ok env TZD_FLOW=list $T/tzd --host -O2 -w host.c -o "$O/host2"
ok test -x "$O/host2"
# Kernel mode (task #144): the memory of a group -- a variable, members
# of each object of a struct -- and the functions that store into it.
KT="$T/tzd --host -ftzd-kernel -ftzd-native=../kernel/native.list -fgnu89-inline -Os -mcmodel=kernel -fno-omit-frame-pointer -w -include kernel/gk.h -c"
env TZD_KERNEL_FLOW=1 $KT kernel/k.c -o "$O/k.o" 2>"$O/k.err" && env TZD_KERNEL_FLOW=1 $KT kernel/groups.c -o "$O/kg.o" 2>>"$O/k.err" \
  || { echo "FAIL: kernel build"; head "$O/k.err"; fail=$((fail+1)); }
$T/tzd-flow --all "$O/k.o" "$O/kg.o" >"$O/outk" 2>&1
kl() { grep -q "group $1: $2 (k.c:[0-9]*) $3 and is not named by the group" "$O/outk"; }
ok kl settings poke "stores into its memory (through a pointer that may be to it)"
# What an allocator (attribute malloc) returns is new memory.
ok kl settings use_old "stores into its memory (through a pointer that may be to it)"
ok test -z "$(grep ": use_new (" "$O/outk")"
for f in bad_gid bad_inner bad_all bad_copy bad_clear; do ok kl ident $f "stores into its memory"; done
# The same from a function that has a name (a writer of another group).
for f in named_copy named_clear; do ok kl ident $f "stores into its memory"; done
ok kl ident bad_set "passes its memory to memset"
for f in set_knob set_uid ok_b bad_knob; do ok test -z "$(grep ": $f (" "$O/outk")"; done
ok grep -q "group ident: its memory is 3 place(s) .* 9 function(s) store into them: 1 named by the group, 8 not (8 of these name the memory in the store; 0 store through a pointer the search followed)" "$O/outk"
ok grep -q "group settings: .* 3 function(s) store into them: 0 named by the group, 3 not (0 of these name the memory in the store; 3 store" "$O/outk"
# A member that is an array of structs or a struct: a store into a
# member of an element, and a store into a member through a pointer to
# the element, are stores into the group's memory.
for f in bad_var bad_const bad_ptr sub_cur; do ok kl limits $f "stores into its memory.*"; done
for f in set_lim sub_free via_one via_arr other_lim plain_b; do ok test -z "$(grep ": $f (" "$O/outk")"; done
ok grep -q "group limits: its memory is 3 place(s) .* 5 function(s) store into them: 1 named by the group, 4 not" "$O/outk"
# fields= with a member of an unnamed struct, and with the path to a
# member of a member that is a struct (task #151).
for f in bad_pgd bad_base; do ok kl space_top $f "stores into its memory"; done
for f in bad_nuid bad_ngid bad_node; do ok kl node_owner $f "stores into its memory"; done
for f in set_pgd ok_a set_mode ok_x; do ok test -z "$(grep ": $f (" "$O/outk")"; done
# Members that share their bytes with another member through a union:
# a store into that member, and one through a pointer to it, are stores
# into the group's memory (task #144).
ok kl area_range bad_rcu "stores into its memory"
ok kl area_range put_link "stores into its memory (through a pointer that may be to it)"
for f in set_range free_area ok_flags; do ok test -z "$(grep ": $f (" "$O/outk")"; done
# The bytes of the part: pgd..base is 16..32 of a struct space; mode..gid
# of member node (at 24) is 32..44 of a struct wrap.
ok test "$(objdump -s -j tzd_mem "$O/kg.o" | grep -c ' 10000000 20000000 \| 20000000 2c000000 ')" = 2
# The two members are in the same struct; the path goes through structs.
fbad() { sed "s|^// @tzd memory=slab:space fields=space.pgd..base|// @tzd memory=slab:space fields=$1|" kernel/gk.h >"$O/gkf.h"
  $T/tzd --host -ftzd-kernel -ftzd-native=../kernel/native.list -fgnu89-inline -Os -mcmodel=kernel -w -include "$O/gkf.h" -c kernel/groups.c -o "$O/kgf.o" 2>&1 | grep -q "knows no complete struct or union with these members"; }
ok fbad space.pgd..d
ok fbad space.count.pgd
ok fbad space.nosuch
# A member that is a pointer with no type: the search stops and says so.
# The group states the member (kept=): fine.  Not stated: cannot follow,
# an error with --strict.
ok grep -q "group settings: a pointer to its memory is kept in member tab.data, a pointer with no type, as the group states: the search stops there (the address of variable knob)" "$O/outk"
ok test -z "$(grep ": via_tab (" "$O/outk")"
ok grep -q "group settings: cannot follow: a pointer to its memory is kept in member tab3.arg, a pointer with no type, and the search stops there (.*).  State it: // @tzd kept=tab3.arg group=settings" "$O/outk"
ok test -z "$(grep ": via_tab3 (" "$O/outk")"
$T/tzd-flow --strict "$O/k.o" "$O/kg.o" >"$O/outs" 2>&1; ok test $? = 1
ok test -z "$(grep "tab.data" "$O/outs")"
# With the member stated too, nothing is lost.
sed 's|^// @tzd kept=tab.data group=settings|&\n// @tzd kept=tab3.arg group=settings|' kernel/gk.h >"$O/gk2.h"
KT2="$T/tzd --host -ftzd-kernel -ftzd-native=../kernel/native.list -fgnu89-inline -Os -mcmodel=kernel -fno-omit-frame-pointer -w -include $O/gk2.h -c"
env TZD_KERNEL_FLOW=1 $KT2 kernel/k.c -o "$O/k2.o" 2>"$O/k2.err" && env TZD_KERNEL_FLOW=1 $KT2 kernel/groups.c -o "$O/kg2.o" 2>>"$O/k2.err"
$T/tzd-flow --strict "$O/k2.o" "$O/kg2.o" >"$O/outs2" 2>&1; ok test $? = 0
# A statement that is wrong stops the compiler: a typed member, a struct
# the unit of the groups does not know, a group that is not there.
kbad() { sed "s|^// @tzd kept=tab.data group=settings|// @tzd kept=$1|" kernel/gk.h >"$O/gkb.h"
  $T/tzd --host -ftzd-kernel -ftzd-native=../kernel/native.list -fgnu89-inline -Os -mcmodel=kernel -w -include "$O/gkb.h" -c kernel/groups.c -o "$O/kgb.o" 2>&1 | grep -q "$2"; }
ok kbad "tab2.p group=settings" "the member is not a pointer with no type"
ok kbad "nosuch.data group=settings" "knows no struct or union"
ok kbad "tab.data group=nogroup" "no group .*nogroup.* in this unit"
ok kbad "tab.data" "@tzd kept=.* annotation is"
ok kl settings via_typed "stores into its memory (through a pointer that may be to it)"
# Memory with no variable and no type: blind, unless a function's result
# is taken as the memory of the group.
ok grep -q "group pages: memory pages is told at run time only" "$O/outk"
ok test -z "$(grep ": bad_page (" "$O/outk")"
$T/tzd-flow --all --from=pages:page_of "$O/k.o" "$O/kg.o" >"$O/outf" 2>&1
ok grep -q "group pages: bad_page (k.c:[0-9]*) stores into its memory (through a pointer that may be to it) and is not named by the group" "$O/outf"
ok test -z "$(grep ": fill_page (" "$O/outf")"
ok grep -q "group pages: taking what page_of return(s) as its memory (3 call(s)): 2 function(s) store through it: 1 named by the group, 1 not" "$O/outf"
# Without TZD_KERNEL_FLOW a kernel unit has no records.
$KT kernel/k.c -o "$O/k0.o" 2>/dev/null; ok test -z "$(objdump -h "$O/k0.o" | grep tzd_flow)"
echo "pass=$pass fail=$fail"
[ $fail -eq 0 ] || { sed -n 1,40p "$O/out"; sed -n 1,20p "$O/outk"; exit 1; }
