# Reference: run-time stops

[TzD documentation](../README.md) › Reference › Run-time stops

## Contents

- [What a stop is](#what-a-stop-is)
- [How to read the message](#how-to-read-the-message)
- [Stops of the bounds check](#stops-of-the-bounds-check)
- [Stops of pointer slots](#stops-of-pointer-slots)
- [Stops of the heap](#stops-of-the-heap)
- [Stops of write groups and reach](#stops-of-write-groups-and-reach)
- [Stops of function pointers](#stops-of-function-pointers)
- [Stops at start-up](#stops-at-start-up)
- [Stops for lack of resources](#stops-for-lack-of-resources)
- [Stops in the kernel](#stops-in-the-kernel)
- [What does not happen](#what-does-not-happen)

## What a stop is

When a check fails the runtime prints a message to standard error and ends the program with `abort` (exit status 134, signal SIGABRT). In the kernel the same event is a panic.

- The stop is **at the statement that breaks the rule**, before the access happens. Memory is as it was.
- There is no handler that lets the program continue, no "report only" mode, and no option that changes a stop into a warning.
- A program that is correct under the rules never stops. A stop in a correct program is a bug of TzD, or a place where the program must state what it means (an annotation or a pragma).

## How to read the message

```
tests/managed/trap_overflow.c:11: tzd: out-of-bounds pointer access
  access : 0x00007fffd7772f80, 1 bytes
  object : 0x00007fffd7772f7c .. 0x00007fffd7772f80 (4 bytes)
  where  : 0 bytes past the end of the object
  bytes  : +0x00: 0x78 0x78 0x78 0x78
  calls  : 0x000000407244 0x0000004013ff 0x00000040113b ...   (addr2line -f -e <program> <address>)
```

| Line | Meaning |
|---|---|
| first line | the source line of the access and the rule |
| `access` | the address and width of the access that was refused |
| `object` | the bounds of the pointer: the object it was made from |
| `where` | the access relative to the object |
| `bytes` | the first bytes of the object |
| `slot`, `value` | (slot stops) the address of the pointer in memory and what it holds |
| `calls` | return addresses of the call chain; `addr2line -f -e PROGRAM ADDRESS` names them |

For stops of write groups a line names the function, the names it was given (if any), and the group's lists:

```
tzd: write to memory of group filecache by tzd_strcpy [its names: tzd_strcpy,strcpy], which is not named by group filecache (filecache: writer=cache_fill)
```

## Stops of the bounds check

| Message | Cause |
|---|---|
| `tzd: out-of-bounds pointer access` | an access outside the pointer's bounds: past the end, before the start, through a pointer with no bytes (a sentinel, a function's address, an integer in a pointer), or through the null pointer |
| `tzd: out-of-bounds pointer access (MPX bound check, #BR)` | the same, found by an MPX instruction (`-ftzd-mpx`) |

See [Pointers and bounds](pointers.md).

## Stops of pointer slots

These stop at the **load** of a pointer from memory, before it is used.

| Message | Cause |
|---|---|
| `tzd: pointer in memory was overwritten by a non-pointer store` | the 8 bytes of the slot were changed by something that is not a pointer store (bytes, an integer, `memset`, code outside TzD) |
| `tzd: pointer in memory has no bounds (not stored as a pointer)` | the slot was never stored as a pointer: uninitialized memory, a union read through the wrong member, a copy made by unchecked code |
| `tzd: pointer in memory points to a local whose block has ended (CWE-562)` | the pointer was stored while the local lived; the local is gone |
| `tzd: pointer slot read by a signal handler while its own thread was storing to it` | a handler interrupted a store to the same slot |
| `libc2d: pointer slot is not 8-byte aligned` | a pointer stored or loaded off an 8-byte boundary (a `packed` layout) |

See [Pointers stored in memory](pointers.md#pointers-stored-in-memory), [Lifetime](lifetime.md#locals-pointers-to-an-ended-block).

## Stops of the heap

| Message | Cause |
|---|---|
| `tzd: use of freed heap memory` | a read or write of a freed block |
| `libc2d: free of memory that is not a live allocation (freed already, or not from malloc)` | double free, free of a local or a global |
| `libc2d: free of a pointer that is not the allocation start` | `free(p + n)` |
| `libc2d: read of heap memory that was never written` | a read of heap bytes before any write |

See [Lifetime and wiping](lifetime.md).

## Stops of write groups and reach

| Message | Cause |
|---|---|
| `tzd: write to memory of group G by F [its names: ...], which is not named by group G (G: writer=... onetime=...)` | a store into grouped memory by a function that does not hold the group |
| `tzd: write into the group section outside any grouped object by F` | a store into the region that holds grouped variables, at an address that belongs to none of them |
| `tzd: access past a member with a declared reach by F, which is not named by group G (...)` | the pointer has a declared reach, but the function using it past the member does not hold the group |
| `tzd: access outside a member with a declared reach (...)` | past the declared limit, also for a holder |
| `tzd: too many members with an open reach at one time` | the ledger is full; see `--reach-limit` |

The message for a reach stop follows the ordinary out-of-bounds message of the same access, so both the bounds and the group are shown.

See [Write group](../annotations/group-writer.md), [Permission for one call](../annotations/onetime.md), [Member reach](../annotations/member-reach.md).

## Stops of function pointers

| Message | Cause |
|---|---|
| `tzd: function pointer member read as a data pointer but it ...` | a `fnptr_holds` member holds a function and is read as data |
| `tzd: data pointer read back as a different type` | a `fnptr_holds` member holds a `T1 *` and is read as a `T2 *` |
| a stop in the interface check | a generic function pointer recovered under another interface than it was registered with |

See [Conversions](conversions.md#function-pointers).

## Stops at start-up

Before `main` the runtime repeats the checks the driver made after linking. A program linked around the driver stops here.

| Message | Cause |
|---|---|
| `tzd: a group has different lists of names in different translation units` | units disagree about a group's `writer=` / `onetime=` lists |
| `tzd: the name G1 in a writer= or onetime= list is not unique: ...` | G1 is the own name of two functions, or a group name and the own name of a function that was not given it |
| `tzd: this program checks bounds with Intel MPX (-ftzd-mpx), ...` | the CPU or the OS has no MPX |

## Stops for lack of resources

The runtime does not continue without its tables.

| Message | Cause |
|---|---|
| `tzd: no memory for the reach ledger`, `tzd: no memory for the table of groups` | the tables could not be allocated |
| `tzd: too many threads for the record of calls` | the per-thread record of who called whom is full |
| a stop in the allocator | the heap region or the bounds table is used up (addresses are never reused) |

## Stops in the kernel

In a kernel built with TzD the runtime is `kc2d`. Messages go to the console with the prefix `[kc2d]`, followed by the return addresses, then a panic.

```
[kc2d] write to memory of group pagecache (a page of the page cache) at 0xffff88803ffdf000 by F, which is not named by group pagecache (pagecache: writer=...)
Kernel panic - not syncing: ...
```

```
[kc2d] arch/x86/kernel/apic/io_apic.c:381: tzd: null pointer access
[kc2d] access 0x0000000000000010 n 0x0000000000000008 object 0x0000000000000000 size 0x0000000000000000
```

At boot the kernel runtime also stops when a `memory=slab:CACHE` annotation names a cache that does not exist once the initcalls have run, and when a listed name is not unique. See [Kernel mode](kernel-mode.md).

## What does not happen

- A stop is never delayed to a later, unrelated statement: the check is before the access.
- A stop does not leave a partial write. The refused access did not happen.
- A stopped program does not run cleanup handlers (`atexit`) with its state: it aborts.
- The message never contains a guess. When the runtime does not know an object (a pointer with no bounds) it says so.
