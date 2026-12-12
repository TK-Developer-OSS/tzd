#!/bin/sh
# The write groups of the kernel, checked from inside the kernel (tasks
# #140 to #143): tests/kernel/kc2d/tzd_selftest.c, run at the start when the
# command line says tzd_selftest=N.  Forty-three boots in QEMU:
#   1  a tmpfs file is written the regular way: the kernel goes on to init,
#      and init writes files on tmpfs and ramfs in many regular ways
#   2  a function the group of the page cache does not name stores into
#      the file's page: the kernel stops at the store
#   3  the same through memset: the kernel stops in memset
#   4  a function the group of the settings does not name assigns to a
#      variable of the group: the kernel stops at the store (task #142)
#   5  the same through a pointer   6  the same through memset (the
#      group of the settings does not name memset at all)
#   7  a function the group of the credentials does not name stores
#      into a member of a struct cred: the kernel stops (task #142)
#   8  a store outside the group's members passes; an assignment of the
#      whole struct stops   9  a memset over members stops
#  10  a function the group of the page tables does not name stores
#      into an entry of a process's page table: the kernel stops
#      (task #142)   11  the same through memset
#  12  the reach of a member (task #143): a holder of its group, a
#      onetime function and memset go past the member inside the reach,
#      the holder goes back to the object by a cast, and the entries of
#      the ledger end with their memory: the kernel goes on to init
#  13  a function the group does not name goes past the member: stops
#  14  the holder goes past the end of the reach: stops
#  15  memset for a function the group does not name: stops in memset
#  16  after the release a holder gets no reach at that address: stops
#  17  a function the group does not name casts back to the object and
#      stores past the member: stops
#  18  the credentials a task acts with (task #148): the task changes
#      its fsuid and back, overrides its credentials and reverts, the
#      regular way; then a function the group does not name stores into
#      the task's pointer to its credentials: the kernel stops
#  19  the same through memcpy
#  20  what a task can see (task #149): the task takes a mount namespace
#      and a root of its own, sets its working directory and opens a
#      file, the regular way; then a function the group does not name
#      stores into the task's pointer to its namespaces: the kernel stops
#  21  the same; the store is into the working directory (fs_struct)
#  22  the same; the store is into the namespaces (nsproxy)
#  23  the same; the store is into an open file's pointer to its
#      credentials
#  24  who a task is (task #150): a kernel thread is made and ends and
#      a name is looked up, the regular way; then a function the group
#      does not name stores into the task's tgid: the kernel stops
#  25  the same; the store is into the task's pointer to its parent
#  26  the same; into the task's pointer to its signal handlers
#  27  the same; into a limit of resources of the process
#  28  the same; into the pointer to the table of open files
#  29  the same; into a name's pointer to its file (dentry)
#  30  the same; into an open file's table of operations (task #151)
#  31  the same; into what the process does at a signal
#  32  the same; into the task's pointer to its address space
#  33  the same; into the task's pointer to its kernel stack
#  34  an address space (task #152): one is made the regular way; then
#      a function the group does not name stores into its size: stops
#  35  the same; into the user namespace it belongs to
#  36  the same; into the end of its heap
#  37  whose a file is (task #153): two files are opened the regular
#      way; then a function the group does not name stores into the
#      owner of the root directory's inode: stops
#  38  the same; into the mode of an inode of the common cache
#  39  a mapping (task #158): one is made and gets its flags the regular
#      way; then a function the group does not name stores into its
#      pointer to the address space: stops
#  40  the same; into the offset in the file it maps
#  41  a mount (task #161): the root directory is opened the regular way;
#      then a function the group does not name stores into the mount
#      point of its mount: stops
#  42  the same; into the mount's superblock
#  43  the same; into the open file's inode pointer
#  44  what an inode does (task #162): two files are opened the regular
#      way; then a function the group does not name stores into the
#      operations of the root directory's inode: stops
#  45  the same; into the file operations of an inode of the common cache
#  46  which scheduler runs a task (task #163): a task is made the
#      regular way; then a function the group does not name stores into
#      the task's scheduling class: stops
#  47  the same (task #164); into the session leader mark of the
#      task's signal state (its session, group and terminal): stops
#  48  the same (task #165); into the superblock pointer of the root
#      directory's dentry: stops
#  49  the same (task #166); into the lowest out-of-memory adjustment
#      of the task's signal state: stops
#  50  the same (task #167); into the task's personality: stops
# The guest ends each boot itself (reboot, or the stop; QEMU -no-reboot).
#   tests/kernel/run_groups.sh      (KERNEL=<bzImage>; MEM=<MiB>, default 1024:
#   the runtime's table of bounds is 512 MB; TIMEOUT=<s> per boot, default 300)
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
W=$R/work/linux
K=${KERNEL:-$W/build-tzdk/arch/x86/boot/bzImage}
[ -f "$K" ] || { echo "no kernel: run tests/kernel/build_tzd.sh"; exit 1; }
I=$W/initramfs-groups; rm -rf "$I"; mkdir -p "$I/bin" "$I/dev" "$I/proc" "$I/tmp"
cp /usr/bin/busybox "$I/bin/"
mkdir -p "$I/etc"
printf 'root:x:0:0:root:/:/bin/sh\nuser:x:1000:1000:user:/:/bin/sh\n' >"$I/etc/passwd"
printf 'root:x:0:\nusers:x:100:user\nuser:x:1000:\n' >"$I/etc/group"
cat >"$I/init" <<'INIT'
#!/bin/busybox sh
/bin/busybox --install -s /bin
echo "written by init" > /tmp/f && cat /tmp/f
ln -s /tmp/f /tmp/l && readlink /tmp/l
: > /tmp/f
# More of the regular ways into the page cache: whole and partial pages,
# append, a write past the end, copies from file to file (sendfile),
# through a pipe, shrinking and growing, and the same on ramfs.
paths() {
  d=$1
  dd if=/bin/busybox of=$d/a bs=4096 count=3 2>/dev/null || return 1
  dd if=$d/a of=$d/b bs=1000 2>/dev/null && cmp $d/a $d/b || return 2
  echo more >> $d/b || return 3
  dd if=/bin/busybox of=$d/b bs=1 seek=20000 count=10 conv=notrunc 2>/dev/null || return 4
  cat $d/a > $d/c && cmp $d/a $d/c || return 5
  cp /bin/busybox $d/e && cmp /bin/busybox $d/e || return 6
  cat $d/e | cat > $d/g && cmp $d/e $d/g || return 7
  truncate -s 100 $d/c && truncate -s 10000 $d/c || return 8
  [ "$(dd if=$d/c bs=1 skip=100 2>/dev/null | tr -d '\000' | wc -c)" = 0 ] || return 9
  head -c 5000 $d/a | tee $d/t > /dev/null && [ "$(wc -c < $d/t)" = 5000 ] || return 10
  ln -s $d/a $d/s && cmp $d/s $d/a || return 11
  rm $d/a $d/b $d/c $d/e $d/g $d/t $d/s
}
mkdir /mnt && mount -t ramfs none /mnt || echo "TZD-PATHS-FAIL mount"
paths /tmp; r1=$?; paths /mnt; r2=$?
if [ "$r1$r2" = 00 ]; then echo "TZD-PATHS-OK"; else echo "TZD-PATHS-FAIL tmpfs=$r1 ramfs=$r2"; fi
# The settings of /proc/sys that belong to a group (task #142): the
# regular way to change them is a write to the file.
set1() { echo "$2" > /proc/sys/$1 && [ "$(cat /proc/sys/$1)" = "$2" ]; }
sysctls() {
  mount -t proc none /proc || return 1
  set1 kernel/kptr_restrict 1 || return 2
  set1 kernel/dmesg_restrict 1 || return 3
  set1 kernel/randomize_va_space 1 || return 4
  set1 vm/mmap_min_addr 8192 || return 5
  set1 fs/suid_dumpable 2 || return 6
  set1 fs/protected_symlinks 1 || return 7
  set1 fs/protected_hardlinks 1 || return 8
  set1 fs/protected_fifos 2 || return 9
  set1 fs/protected_regular 2 || return 10
  set1 kernel/perf_event_paranoid 3 || return 11
  set1 kernel/overflowuid 65533 || return 12
  set1 kernel/overflowgid 65533 || return 13
  set1 kernel/poweroff_cmd /bin/true || return 14
  echo "4294967295 255" > /proc/sys/kernel/usermodehelper/bset || return 15
  [ "$(cat /proc/sys/kernel/usermodehelper/bset | tr -s ' \t' ' ')" = "4294967295 255" ] || return 16
}
sysctls; r=$?
if [ $r = 0 ]; then echo "TZD-SYSCTL-OK"; else echo "TZD-SYSCTL-FAIL $r"; fi
# The credentials (task #142): the regular ways to change who a task
# is -- another user through su (the groups, the group id, the user
# id), a new program, the capability sets, the check of access(2).
creds() {
  [ "$(su user -c 'id -u; id -g; id -G' | tr '\n' ' ')" = "1000 1000 1000 100 " ] || return 1
  [ "$(id -u)" = 0 ] || return 2
  setpriv --inh-caps=-chown true || return 3
  setpriv --nnp true || return 4
  [ -r /etc/passwd ] && [ -w /tmp ] || return 5
  echo secret > /tmp/rootfile && chmod 600 /tmp/rootfile || return 6
  su user -c '[ ! -r /tmp/rootfile ] && [ ! -w /tmp/rootfile ]' || return 6
  (exit 0) && sh -c 'exit 0' || return 7
}
creds; r=$?
if [ $r = 0 ]; then echo "TZD-CRED-OK"; else echo "TZD-CRED-FAIL $r"; fi
echo "TZD-BOOT-OK"
reboot -f
INIT
chmod +x "$I/init"
(cd "$I" && find . | cpio -o -H newc 2>/dev/null | gzip -9) >"$W/initramfs-groups.cpio.gz"
fail=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2' want '$3'"; fail=1; fi; }
boot() {
  timeout "${TIMEOUT:-300}" qemu-system-x86_64 -m "${MEM:-1024}" -nographic -no-reboot -kernel "$K" \
    -initrd "$W/initramfs-groups.cpio.gz" -append "console=ttyS0 panic=-1 nokaslr tzd_selftest=$1" \
    </dev/null >"$W/groups-$1.log" 2>&1
}
boot 1; L=$W/groups-1.log
check "1 the groups are on"      "$(grep -c '^\[kc2d\] groups: .*the page cache has a group' "$L")" 1
check "1 regular write"          "$(grep -c 'TZD-SELFTEST pagecache: the regular write passed' "$L")" 1
check "1 no failure"             "$(grep -c 'TZD-SELFTEST.*FAIL\|\[kc2d\] write to memory' "$L")" 0
check "1 init wrote its file"    "$(grep -c '^written by init' "$L")" 1
check "1 the regular ways"       "$(grep -c '^TZD-PATHS-OK' "$L")" 1
check "1 the settings"           "$(grep -c '^TZD-SYSCTL-OK' "$L")" 1
check "1 the credentials"        "$(grep -c '^TZD-CRED-OK' "$L")" 1
check "1 a slab cache has a group" "$(grep -c '^\[kc2d\] groups: .* parts of slab caches have a group' "$L")" 1
check "1 page tables have a group" "$(grep -c '^\[kc2d\] groups: .*the page tables of processes have a group' "$L")" 1
check "1 variables have a group" "$(grep -c '^\[kc2d\] groups: .* variables have a group' "$L")" 1
check "1 the ledger of the reach" "$(grep -c '^\[kc2d\] groups: .*the reach of members is kept in a ledger of at most 163840 entries' "$L")" 1
check "1 boot"                   "$(grep -c TZD-BOOT-OK "$L")" 1
boot 2; L=$W/groups-2.log
check "2 regular write"          "$(grep -c 'TZD-SELFTEST pagecache: the regular write passed' "$L")" 1
check "2 stopped at the store"   "$(grep -c '\[kc2d\] write to memory of group pagecache (a page of the page cache).* by tzd_grp_selftest' "$L")" 1
check "2 nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-BOOT-OK' "$L")" 0
check "2 the kernel panicked"   "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
check "2 no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
boot 3; L=$W/groups-3.log
check "3 regular write"          "$(grep -c 'TZD-SELFTEST pagecache: the regular write passed' "$L")" 1
check "3 stopped in memset"      "$(grep -c '\[kc2d\] write to memory of group pagecache (a page of the page cache).* by memset (onetime), not called by a function that holds' "$L")" 1
check "3 nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-BOOT-OK' "$L")" 0
check "3 the kernel panicked"   "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
check "3 no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
for n in 4 5 6; do
  boot $n; L=$W/groups-$n.log
  case $n in 4) by='by tzd_var_selftest';; 5) by='by tzd_var_selftest';; 6) by='by memset .*which is not named by group kernel_settings';; esac
  check "$n stopped at the variable" "$(grep -c "\[kc2d\] write to memory of group kernel_settings (a variable).* $by" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
for n in 7 8 9; do
  boot $n; L=$W/groups-$n.log
  case $n in 9) by='by memset (onetime), not called by a function that holds';; *) by='by tzd_cred_selftest';; esac
  check "$n made the regular way"   "$(grep -c 'TZD-SELFTEST cred: a new set of credentials was made the regular way' "$L")" 1
  [ $n = 8 ] && check "8 outside the members"   "$(grep -c "TZD-SELFTEST cred: a store outside the group's members passed" "$L")" 1
  check "$n stopped at the object"  "$(grep -c "\[kc2d\] write to memory of group cred_identity (an object of a slab cache).* $by" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
for n in 10 11; do
  boot $n; L=$W/groups-$n.log
  case $n in 11) by='by memset .*which is not named by group pagetable';; *) by='by tzd_pt_selftest';; esac
  check "$n made the regular way"   "$(grep -c 'TZD-SELFTEST pagetable: the page tables were made and an entry set the regular way' "$L")" 1
  check "$n stopped at the table"   "$(grep -c "\[kc2d\] write to memory of group pagetable (a page table).* $by" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
boot 12; L=$W/groups-12.log
check "12 past the member, inside the reach" "$(grep -c 'TZD-SELFTEST reach: a holder, a onetime function and memset went past the member inside its reach' "$L")" 1
check "12 the entries end with the memory"  "$(grep -c 'TZD-SELFTEST reach: the entries ended with their memory' "$L")" 1
check "12 no failure"             "$(grep -c 'TZD-SELFTEST.*FAIL\|NOT STOPPED\|\[kc2d\] access' "$L")" 0
check "12 no fault on the way"    "$(grep -c 'general protection fault\|Oops\|Kernel panic' "$L")" 0
check "12 boot"                   "$(grep -c TZD-BOOT-OK "$L")" 1
for n in 13 14 15 16 17; do
  boot $n; L=$W/groups-$n.log
  case $n in
    13|17) why='\[kc2d\] the object is a member with a declared reach of group tzd_selftest_reach: the function is not named by the group (tzd_selftest_reach: writer=';;
    14) why='\[kc2d\] access outside the declared reach of a member of group tzd_selftest_reach (the reach: 24 bytes';;
    15) why='\[kc2d\] access past a member with a declared reach of group tzd_selftest_reach by memset (onetime), not called by a function that holds';;
    16) why='TZD-SELFTEST reach: a new object is at the address of the released one';;
  esac
  check "$n the regular ways first" "$(grep -c 'TZD-SELFTEST reach: a holder, a onetime function and memset went past the member inside its reach' "$L")" 1
  check "$n the reason of the stop" "$(grep -c "$why" "$L")" 1
  [ $n = 16 ] && check "16 no reach is open there" "$(grep -c '\[kc2d\] .*a member with a declared reach' "$L")" 0
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: .*tzd: out-of-bounds pointer access' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
for n in 18 19; do
  boot $n; L=$W/groups-$n.log
  case $n in 19) by='by memcpy (onetime), not called by a function that holds';; *) by='by tzd_tcred_selftest';; esac
  check "$n the fsuid the regular way" "$(grep -c 'TZD-SELFTEST taskcred: the fsuid was changed and changed back the regular way' "$L")" 1
  check "$n override the regular way" "$(grep -c 'TZD-SELFTEST taskcred: the credentials were overridden and reverted the regular way' "$L")" 1
  check "$n stopped at the task"    "$(grep -c "\[kc2d\] write to memory of group task_cred (an object of a slab cache).* $by" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 20 to 23 (task #149): what a task can see.  The regular ways pass
# (unshare, set_fs_pwd, an open); a store by a function with no name
# stops: into the task's pointers (20), the root and working directory
# (21), the namespaces (22), the credentials of an open file (23).
for n in 20 21 22 23; do
  boot $n; L=$W/groups-$n.log
  case $n in 20) g=task_world;; 21) g=fs_root;; 22) g=nsproxy_set;; 23) g=file_cred;; esac
  check "$n unshare the regular way" "$(grep -c 'TZD-SELFTEST world: the task took a mount namespace and a root of its own the regular way' "$L")" 1
  check "$n chdir and open the regular way" "$(grep -c 'TZD-SELFTEST world: the working directory was set and a file opened the regular way' "$L")" 1
  check "$n stopped at $g"          "$(grep -c "\[kc2d\] write to memory of group $g (an object of a slab cache).* by tzd_world_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 24 to 29 (task #150): who a task is.  The regular ways pass (a kernel
# thread is made and ends, a name is looked up); a store by a function
# with no name stops: into the task's numbers (24), its parents (25),
# its pointers to the signal state (26), the limits of resources (27),
# the pointer to the table of open files (28), a name's file (29); and
# (task #151) an open file's table of operations (30), what a process
# does at a signal (31), the task's pointers to its address space (32)
# and to its kernel stack (33).
for n in 24 25 26 27 28 29 30 31 32 33; do
  boot $n; L=$W/groups-$n.log
  case $n in 24) g=task_ids;; 25) g=task_family;; 26) g=task_signal;; 27) g=rlimits;; 28) g=files_table;; 29) g=dentry_target;; 30) g=file_mode;; 31) g=sig_actions;; 32) g=task_mm;; 33) g=task_stack;; esac
  check "$n a task and an open the regular way" "$(grep -c 'TZD-SELFTEST who: a task was made and a file opened the regular way' "$L")" 1
  check "$n stopped at $g"          "$(grep -c "\[kc2d\] write to memory of group $g (an object of a slab cache).* by tzd_who_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 34 to 36 (task #152): an address space.  One is made the regular way
# (mm_alloc); a store by a function with no name stops: into its size
# (34), the user namespace it belongs to (35), the end of its heap (36).
for n in 34 35 36; do
  boot $n; L=$W/groups-$n.log
  case $n in 34) g=mm_top;; 35) g=mm_owner;; 36) g=mm_layout;; esac
  check "$n an address space the regular way" "$(grep -c 'TZD-SELFTEST mm: an address space was made the regular way' "$L")" 1
  check "$n stopped at $g"          "$(grep -c "\[kc2d\] write to memory of group $g (an object of a slab cache).* by tzd_mm_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 37 and 38 (task #153): whose a file is.  Two files are opened the
# regular way; a store by a function with no name stops: into the owner
# of the root directory's inode (37), into the mode of an inode of the
# cache of all file systems (38).
for n in 37 38; do
  boot $n; L=$W/groups-$n.log
  check "$n two files the regular way" "$(grep -c 'TZD-SELFTEST inode: two files were opened the regular way' "$L")" 1
  check "$n stopped at inode_owner" "$(grep -c "\[kc2d\] write to memory of group inode_owner (an object of a slab cache).* by tzd_ino_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 39 and 40 (task #158): a mapping.  One is made and gets its flags the
# regular way; a store by a function with no name stops: into its
# pointer to the address space (39), the offset in the file it maps (40).
for n in 39 40; do
  boot $n; L=$W/groups-$n.log
  case $n in 39) g=vma_prot;; 40) g=vma_file;; esac
  check "$n a mapping the regular way" "$(grep -c 'TZD-SELFTEST vma: a mapping was made and got its flags the regular way' "$L")" 1
  check "$n stopped at $g"          "$(grep -c "\[kc2d\] write to memory of group $g (an object of a slab cache).* by tzd_vma_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 41 to 43 (task #161): a mount and an open file.  The root directory
# is opened the regular way; a store by a function with no name stops:
# into the mount point (41), the mount's superblock (42), the file's
# inode pointer (43).
for n in 41 42 43; do
  boot $n; L=$W/groups-$n.log
  case $n in 41) g=mount_place;; 42) g=mount_target;; 43) g=file_target;; esac
  check "$n the root the regular way" "$(grep -c 'TZD-SELFTEST mount: the root directory was opened the regular way' "$L")" 1
  check "$n stopped at $g"          "$(grep -c "\[kc2d\] write to memory of group $g (an object of a slab cache).* by tzd_mnt_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 44 and 45 (task #162): what an inode does.  Two files are opened the
# regular way; a store by a function with no name stops: into the
# inode's operations (44), its file operations (45).
for n in 44 45; do
  boot $n; L=$W/groups-$n.log
  check "$n two files the regular way" "$(grep -c 'TZD-SELFTEST inode: two files were opened the regular way' "$L")" 1
  check "$n stopped at inode_ops"   "$(grep -c "\[kc2d\] write to memory of group inode_ops (an object of a slab cache).* by tzd_ino_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
# 46 to 50 (task #163 to #167): a store by a function with no name
# stops: into the task's scheduling class (46), the session leader
# mark of its signal state (47), the superblock pointer of a dentry (48),
# the lowest out-of-memory adjustment of a process (49), a task's
# personality (50).
for n in 46 47 48 49 50; do
  boot $n; L=$W/groups-$n.log
  case $n in 46) g=task_sched;; 47) g=session_tty;; 48) g=dentry_ops;; 49) g=oom_adj;; 50) g=task_personality;; esac
  check "$n a task and an open the regular way" "$(grep -c 'TZD-SELFTEST who: a task was made and a file opened the regular way' "$L")" 1
  check "$n stopped at $g"          "$(grep -c "\[kc2d\] write to memory of group $g (an object of a slab cache).* by tzd_who_selftest" "$L")" 1
  check "$n nothing after the stop" "$(grep -c 'NOT STOPPED\|TZD-SELFTEST.*FAIL\|TZD-BOOT-OK' "$L")" 0
  check "$n the kernel panicked"    "$(grep -c '^Kernel panic - not syncing: tzd: write to memory of a group' "$L")" 1
  check "$n no fault on the way"    "$(grep -c 'general protection fault\|Oops' "$L")" 0
done
[ $fail = 0 ] && echo "kernel groups: all ok" || { echo "kernel groups: FAILED (logs: $W/groups-N.log)"; exit 1; }
