# Reference: kernel mode

[TzD documentation](../README.md) › Reference › Kernel mode

## Contents

- [What kernel mode is](#what-kernel-mode-is)
- [Real addresses](#real-addresses)
- [The kernel runtime](#the-kernel-runtime)
- [Native functions and assembly](#native-functions-and-assembly)
- [Write groups in the kernel](#write-groups-in-the-kernel)
- [Permission for one call in the kernel](#permission-for-one-call-in-the-kernel)
- [The search is part of the build](#the-search-is-part-of-the-build)
- [Checks at boot](#checks-at-boot)
- [Differences from user mode](#differences-from-user-mode)
- [State of the Linux build](#state-of-the-linux-build)

## What kernel mode is

`-ftzd-kernel` compiles code that runs on bare metal: an operating system kernel. The checks are the same as in user mode. Two things differ: the code may use real addresses, and the runtime is the kernel's own (`kc2d`), linked into the kernel image.

Kernel mode is the *strict* mode for code with the freedom of bare metal. It allows more (real addresses) and therefore states more (which memory belongs to which group).

## Real addresses

In user mode an integer made a pointer is a compile error. A kernel cannot be written that way: it gets addresses from the firmware, from page tables, from registers.

In kernel mode a pointer made from a raw address (an integer, an output of an `asm`, the result of a native function) gets its bounds from the runtime, which looks up the memory region the address is in:

- An address inside memory the runtime knows (the kernel image, the direct mapping, a `vmalloc` area, a kernel stack) gets the bounds of that region. The regions are coarse: a real address is bounded by the region, not by the single object.
- An address in nothing the runtime knows gets no bounds: an access through it stops.

A pointer made the ordinary way (`&x`, an array, a member, the result of a compiled allocator function) has the bounds of its object as in user mode. Real addresses are the exception, and the kernel has few places that need them.

Constraint: only code compiled with `-ftzd-kernel` may do this. The same source compiled in user mode is refused.

## The kernel runtime

`kc2d` does in the kernel what libc2d does in a process:

- the bounds table for pointer slots,
- the map of regions for real addresses,
- wiping of freed slab objects and pages,
- the tables of groups and names, and the check of every store into grouped memory,
- the stop: a message on the console and a panic.

## Native functions and assembly

Functions written in assembly use the native calling convention. They are listed in a file given with `-ftzd-native=FILE`, one name a line. A call to a listed function passes addresses; a pointer it returns is a real address and gets its bounds from the runtime.

Assembly is outside the checks. For write groups this matters: a store made by assembly (a `rep movs` in a copy routine) is checked at the **call** into the routine, with the destination range, by the compiled caller.

## Write groups in the kernel

The kernel's important data is put under [write groups](../annotations/group-writer.md). Because the kernel's source is compiled as it is, the annotations are not written into it. They are collected in one header given to every unit, and they name their target:

```c
// @tzd memory=pagecache group=pagecache writer=generic_perform_write,... onetime=...
// @tzd memory=slab:cred fields=cred.uid..group_info group=cred_identity writer=... onetime=...
// @tzd variable=mmap_min_addr group=kernel_settings
```

| Target | Annotation | Page |
|---|---|---|
| memory the runtime knows by kind: page-cache pages, page-table pages | `memory=pagecache`, `memory=pagetable` | [Kernel memory](../annotations/kernel-memory.md) |
| objects of a slab cache, or a range of members in each object | `memory=slab:CACHE fields=TYPE.FIRST..LAST` | [Kernel memory](../annotations/kernel-memory.md#slab-objects) |
| a global variable | `variable=NAME group=G` | [Write group](../annotations/group-writer.md#written-away-from-the-variable) |
| a member that keeps an untyped pointer to grouped memory | `kept=TYPE.FIELD group=G` | [Stated stops of the search](../annotations/kept.md) |

The check at run time: before a store through a pointer, the compiled code asks the runtime whether the destination belongs to a group. If it does and the running function does not hold the group, the kernel stops:

```
[kc2d] write to memory of group cred_identity (an object of a slab cache) at 0xffff8880... by F, which is not named by group cred_identity
```

Groups in the Linux 6.12 build (2026-12-12): the page cache, page tables, security-relevant sysctl variables, credentials (`cred`), and ranges of members in `task_struct`, `fs_struct`, `nsproxy`, `file`, `signal_struct`, `sighand_struct`, `files_struct`, `dentry`, `mm_struct` and `inode`.

## Permission for one call in the kernel

[`onetime=`](../annotations/onetime.md) works in the kernel as in user mode: the slab allocator's functions, `memcpy` and `memset` are not writers of anything. They are listed in `onetime=` and hold a group only while they run in a call made by a holder, level by level.

```c
// ... writer=prepare_creds,commit_creds onetime=kmem_cache_alloc_noprof,slab_alloc_node,...,memcpy
```

Each level of the call chain is listed. A function in between that is not named ends the chain.

## The search is part of the build

The kernel build ends with `bin/tzd-flow --strict --all` over the whole kernel. For every group it lists the functions that store into the group's memory and are not named.

- A function found this way is added to the list (if it is a rightful writer) before the kernel ever boots. The lists are not grown by booting and waiting for a stop.
- Where the search cannot follow a pointer (an untyped member, an indirect call it cannot resolve), the build fails until the place is stated.
- The run-time check does not depend on the search: a function the search did not see still stops when it stores.

## Checks at boot

Early in boot the kernel runtime joins the tables and stops the kernel when:

- a listed name is not unique (the own name of two functions),
- a `memory=slab:CACHE` line names a cache that does not exist. Caches made later by initcalls are looked up again at the end of each initcall level; one that is still missing after the device level stops the kernel. Until its level ends, such a late cache is not yet checked.

## Differences from user mode

| | User mode | Kernel mode |
|---|---|---|
| Integer to pointer | compile error | bounds from the runtime |
| Runtime | libc2d / libd | kc2d, in the kernel image |
| Stop | exit status 134 | panic |
| Group on heap memory | not yet | `memory=slab:...`, `memory=pagecache`, `memory=pagetable` |
| Where annotations are | at the declaration, or by name from a header | by name, in one header; the lists in one unit ([unit=groups](../annotations/unit-groups.md)) |
| The search | at link, for member reach | at the end of the build, also for stores into group memory |
| `-ftzd-mpx` | experimental | not available |

## State of the Linux build

Linux 6.12 builds with TzD and boots under QEMU with one or two CPUs. The source is unchanged except for a small set of patches (`tests/kernel/patches`) for code the rules require to be written differently, and annotation headers.

Known limits:

- The kernel's bounds table has no locking for concurrent access from several CPUs yet.
- The kernel's assembly is outside the checks.
- Objects of different groups on one slab page are told apart by the cache and the member range, not by hardware.
- It is not verified against any specific CVE in the kernel.
