# Annotation: kernel memory

[TzD documentation](../README.md) › [Annotations](README.md) › Kernel memory

```c
// @tzd memory=NAME group=G writer=G1,G2 onetime=G3,G4
```

Kernel mode only (`-ftzd-kernel`).

## Contents

- [Purpose](#purpose)
- [Form](#form)
- [What is enforced](#what-is-enforced)
- [Variation: the page cache](#variation-the-page-cache)
- [Variation: page tables](#variation-page-tables)
- [Slab objects](#slab-objects)
- [Variation: a range of members](#variation-a-range-of-members)
- [Variation: one member](#variation-one-member)
- [Variation: members of unnamed structs and nested paths](#variation-members-of-unnamed-structs-and-nested-paths)
- [Variation: several groups in one cache](#variation-several-groups-in-one-cache)
- [Variation: one group over several caches](#variation-one-group-over-several-caches)
- [The allocator in onetime](#the-allocator-in-onetime)
- [Constraints](#constraints)
- [Errors and stops](#errors-and-stops)
- [How a group is added](#how-a-group-is-added)

## Purpose

In a kernel the data that matters is not in global variables. It is in pages and in objects handed out by allocators: the contents of files in the page cache, page tables, credentials, the structures that say who a task is and what it may reach. A [write group on a variable](group-writer.md) cannot name them.

`memory=` puts memory that the kernel runtime knows by kind under a group. A store into it by a function that does not hold the group stops the kernel, although the store is in bounds and the memory is live.

## Form

```
// @tzd memory=NAME [fields=TYPE.FIRST..LAST] group=G [writer=G1,...] [onetime=G3,...]
```

It names its target, so it applies where it stands and to no following declaration. It is written in the header that holds the kernel's lists.

| Key | Value |
|---|---|
| `memory` | what the runtime knows the memory as: `pagecache`, `pagetable`, or `slab:CACHE` |
| `fields` | (slab only) the part of each object that belongs to the group; without it, the whole object |
| `group` | the group (one name) |
| `writer`, `onetime` | the group's lists; left out on later lines of the same group |

`NAME` is letters, digits, `_`, `-` and `:`.

## What is enforced

Before a store through a pointer, compiled kernel code asks the runtime whether the destination belongs to a group. The runtime finds out from the address:

| Memory | How the runtime knows |
|---|---|
| `pagecache` | the page's own records in the kernel say it holds the contents of a file |
| `pagetable` | the page is a page-table page |
| `slab:CACHE` | the address is inside an object of that cache, and (with `fields=`) inside the stated range of members |

If the memory has a group and the running function does not hold it, the kernel stops:

```
[kc2d] write to memory of group cred_identity (an object of a slab cache) at 0xffff8880... by F, which is not named by group cred_identity
```

The check covers stores by compiled C, the memory functions (`memcpy`, `memset` and their relatives, by their destination range), and calls into copy routines written in assembly (checked at the call, with the destination range).

Reading is not restricted.

## Variation: the page cache

```c
// @tzd memory=pagecache group=pagecache writer=generic_perform_write,... onetime=...
```

A page that holds the contents of a file (a folio with a file's mapping, tmpfs included). Not anonymous memory, not a slab, not a page table.

The writers are the functions that write file contents on behalf of `write()` and its relatives. A function that gets hold of a page-cache page some other way (handed out by reference for reading, for example to be spliced or used as the source of an operation) and stores into it is not among them and is stopped at the store.

This is the kernel-side form of the problem write groups were made for: a shared cache changed in place by code that is not its writer.

## Variation: page tables

```c
// @tzd memory=pagetable group=pagetable writer=native_set_pte,native_set_pmd,... onetime=...
```

The pages that hold page-table entries. The writers are the functions that set and clear entries. Anything else that stores into a page-table page stops.

## Slab objects

```c
// @tzd memory=slab:cred fields=cred.uid..group_info group=cred_identity writer=prepare_creds,... onetime=...
```

`slab:CACHE` names a slab cache by the name it was created with (the first argument of `kmem_cache_create`). Every object of that cache belongs to the group, or with `fields=` the stated part of every object.

Without `fields=` the whole object is in the group, including members that generic code writes (reference counts, list links, locks). Usually that is too much; the next variations narrow it.

The kernel runs with `slab_nomerge`, so that a cache holds objects of one type.

## Variation: a range of members

```
fields=TYPE.FIRST..LAST
```

The bytes from the start of member `FIRST` to the end of member `LAST` of struct `TYPE`, in each object. `FIRST` and `LAST` are members of the same struct, `FIRST` not after `LAST`.

```c
// @tzd memory=slab:cred fields=cred.uid..group_info group=cred_identity writer=... onetime=...
```

The user and group ids, the capabilities and the supplementary groups of each `struct cred`. The usage count and the RCU link, which generic code writes, are outside the range and not in the group.

The range is turned into byte offsets when the unit of the lists is compiled, with the kernel's own headers, so it follows the configuration.

## Variation: one member

```
fields=TYPE.FIELD
```

A single member:

```c
// @tzd memory=slab:filp fields=file.f_cred group=file_cred writer=... onetime=...
// @tzd memory=slab:files_cache fields=files_struct.fdt group=files_table writer=... onetime=...
```

## Variation: members of unnamed structs and nested paths

A member of an unnamed struct or union inside `TYPE` is named as C names it, without a path:

```c
// @tzd memory=slab:mm_struct fields=mm_struct.task_size..pgd group=mm_top writer=... onetime=...
```

(The members of `struct mm_struct` are inside an unnamed struct; they are named as if they were direct members.)

A range inside a member that is itself a struct is reached by a path:

```c
// @tzd memory=slab:shmem_inode_cache fields=shmem_inode_info.vfs_inode.i_mode..i_gid group=inode_owner
```

`TYPE.a.b..c`: member `b` to member `c` of the struct that is member `a` of `TYPE`. Both ends of a range are in the same struct. A range whose ends are in different structs is a compile error.

## Variation: several groups in one cache

One cache can carry several groups, each over its own range of members:

```c
// @tzd memory=slab:task_struct fields=task_struct.pid..tgid       group=task_ids    writer=... onetime=...
// @tzd memory=slab:task_struct fields=task_struct.real_parent..parent group=task_family writer=... onetime=...
// @tzd memory=slab:task_struct fields=task_struct.signal..sighand group=task_signal writer=... onetime=...
```

Each range has its own writers. A function that may set a task's parent is not thereby allowed to set its ids.

Rule: one part of a memory, one group. The same `memory=` and `fields=` again must give the same group.

## Variation: one group over several caches

Objects of one type can live in several caches (an `inode` embedded in the per-filesystem inode structures). One group then has one line per cache; the first gives the lists, the others leave them out:

```c
// @tzd memory=slab:inode_cache        fields=inode.i_mode..i_gid                       group=inode_owner writer=... onetime=...
// @tzd memory=slab:proc_inode_cache   fields=proc_inode.vfs_inode.i_mode..i_gid        group=inode_owner
// @tzd memory=slab:shmem_inode_cache  fields=shmem_inode_info.vfs_inode.i_mode..i_gid  group=inode_owner
// @tzd memory=slab:sock_inode_cache   fields=socket_alloc.vfs_inode.i_mode..i_gid      group=inode_owner
```

A cache that is not listed is not in the group: a filesystem added later needs its own line. Forgetting it is not an error; that filesystem's objects are simply not checked.

The same holds for a line with only `fields=` differing, to put two separate ranges of one object into one group.

## The allocator in onetime

A new object is written by the slab allocator (the free pointer, the wipe at release, the initial clearing), and whole objects are copied with `memcpy`. These functions are not writers of credentials or of task structures. They are listed in `onetime=`, level by level, so that they write a group's object only while a holder allocates, releases or copies it:

```
onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,...,memset,memcpy
```

See [Permission for one call](onetime.md). An allocation made by a function that does not hold the group stops in the allocator when it writes the object's grouped part. That is intended: only the group's writers create and destroy its objects.

## Constraints

- Kernel mode only. In a user program `memory=` is a compile error.
- `memory=` lines are read in the [unit of the lists](unit-groups.md). The other units only name their functions.
- `TYPE` must be a complete struct or union in that unit: the unit includes the kernel headers that define the types named.
- A whole-struct `memcpy` or assignment of `TYPE` counts as a store into every member, whatever the size passed.
- Objects of a cache created by an initcall are checked from the end of that initcall level, not from the cache's creation.
- A cache name that never exists stops the kernel at boot (after the device initcalls), so a misspelled name is not silently ignored.
- The number of `memory=` lines and of slab ranges is limited by tables of the compiler and the runtime.
- Statically allocated objects of the same type (`init_task`, `init_cred`) are not slab objects and are not covered by a `slab:` line.
- A range cannot include bytes that generic code writes. In particular, members that share their bytes with a generic link through a union (an RCU head laid over other members, used while the object waits to be freed) cannot be put in a group: the RCU code of unrelated callers writes those bytes. Such members are left out of the range.

## Errors and stops

| Message | Cause |
|---|---|
| `a @tzd memory= annotation is memory=NAME group=G writer=G1,G2 onetime=G3, with fields=TYPE.FIRST..LAST for a part of each object` | malformed |
| `@tzd memory= names memory of the kernel runtime: kernel mode only` | used in a user program |
| `memory M belongs to group G: one memory, one group` | the same memory and fields with another group |
| `... knows no complete struct or union with these members, both in the same struct` | `fields=` names a type or members the unit does not know, or ends in different structs |
| `too many @tzd memory= annotations` | |
| (boot) a stop naming the cache | `slab:CACHE` names no existing cache |
| (run time) `[kc2d] write to memory of group G (...) at ADDRESS by F, which is not named by group G` | a store by a function that does not hold the group |

## How a group is added

1. From the records of the last build, count the functions that store into the members in question.
2. Write the `memory=` line with the writers that are rightful and the allocator chain in `onetime=`.
3. Run the search (`bin/tzd-flow --all --why`) on the existing objects: it lists every function that stores into the range and is not named. Decide for each whether it is a writer or a bug.
4. Rebuild. The build ends with the search in strict mode: an unnamed function is reported, and a place the search cannot follow fails the build until it is stated ([kept=](kept.md)).
5. Boot. A self-written check stores into the range from a function that is not named and must be stopped; the regular paths must run.

The lists are completed by searching the source, not by booting and waiting for stops.
