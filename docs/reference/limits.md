# Reference: limits

[TzD documentation](../README.md) › Reference › Limits

What TzD does not check. A page about rules is not complete without the places the rules do not reach.

## Contents

- [Scope](#scope)
- [Code that is not compiled by TzD](#code-that-is-not-compiled-by-tzd)
- [Internal pools](#internal-pools)
- [Inside one object](#inside-one-object)
- [Lifetime gaps](#lifetime-gaps)
- [Write groups: what is not covered](#write-groups-what-is-not-covered)
- [Stated exceptions](#stated-exceptions)
- [Resource limits](#resource-limits)
- [Threads and several CPUs](#threads-and-several-cpus)
- [Not supported](#not-supported)

## Scope

TzD closes the holes that C itself leaves open: bounds, lifetime, initialization of heap memory, forged pointers, real addresses, and (with annotations) the writer of shared memory.

Logic bugs are outside it: a wrong permission check, a missing authentication step, a race in the program's own logic, an integer that overflows and is then used as a valid length inside the object's bounds. TzD stops a program at a memory-rule violation; it does not know what the program was supposed to do.

Reading is checked for bounds and lifetime, not for *who* reads: there is no read group. Leaks through an in-bounds read of data the function should not see are outside the checks.

## Code that is not compiled by TzD

Only code compiled by `cc1tzd` is checked.

| Code | State |
|---|---|
| the host C library behind `--host` and the default mode | not checked; calls into it are checked at the boundary by rules |
| the parts of libc2d written in plain C | not checked; they are the runtime |
| functions written in assembly | not checked |
| the kernel's assembly | not checked |
| a library linked in as a prebuilt object | not checked; pointer-passing calls do not match the calling convention |

With `--libd` a user program has no such code besides the runtime itself and the system calls.

## Internal pools

A program that carves its own objects out of one `malloc`ed block (an arena, a memory pool) presents one object to TzD. A pointer into the pool has the bounds of the whole block, so an overflow from one part into the next is in bounds and not seen.

- If the allocator states its parts (`__tzd_narrow` when a part is handed out, `__tzd_wipe` when it is given back), each part has its own bounds. The Apache 1.3 build does this through a patch.
- `-ftzd-strpart` (experimental) stops a `char` pointer into a pool of C strings from reaching back into the string before its own. An overflow forward and pools of structures are not covered.

## Inside one object

- The address of a member has the member's bounds, but an index into an array member that stays inside the array is in bounds by definition, whatever the program meant.
- Padding and unused members are part of the object.
- With a declared reach, a holder of the group may reach from the member to the stated limit. Inside that range nothing more is checked: that is the compromise the annotation states.

## Lifetime gaps

- "Never written" is tracked per 16 bytes of heap. An unset field that shares 16 bytes with a written one is not seen.
- Uninitialized **locals** that hold no pointers are not tracked (a local's old contents were wiped when the previous owner's block ended; an uninitialized automatic pointer is null).
- A pointer to an ended local that is kept only in a register, or in a local whose address is never taken, is not marked.

## Write groups: what is not covered

- **Only annotated memory.** Memory without a group has no writer check.
- **User mode: static storage and struct members.** A group on heap objects in user programs is not implemented yet.
- **Granularity.** The whole-program search tells members apart by struct and member name, not by object. It errs on the wide side.
- **The gap between check and store.** On several CPUs another CPU can act between the check and the store.
- **Aliases.** Two mappings of one physical page are two addresses to the check.
- **Late slab caches (kernel).** A cache created by an initcall is checked from the end of that initcall level.
- **Not a sandbox.** A function that holds a group may write all of the group's memory. Groups stop unexpected writers; they do not check what a rightful writer writes.

## Stated exceptions

Every `#pragma tzd` and every `reach=` annotation is a place where the program is allowed more than the default. They are explicit and listed (`tests/*/tzd-*.h` for the builds in this repository), and the compiler prints a `compromise` warning where a reach is used. They are still exceptions: review them as you would review an `unsafe` block.

## Resource limits

| Resource | Behaviour when it runs out |
|---|---|
| address space of the heap (addresses are never reused) | the program stops |
| the bounds table | the program stops |
| the ledger of open reaches (`--reach-limit`, default 163840) | the program stops |
| the per-thread record of calls | the program stops |

A long-running server will reach these. The prototype does not reclaim address space.

Speed: about 20 times slower than the GCC build on pointer-heavy code (2026-11-17). Memory: the kernel guest starts with 2 GB, of which the kernel's bounds table takes 512 MB.

## Threads and several CPUs

- User programs: the bounds table is shared by threads with a per-slot protocol. Thread creation is refused in some builds (`#pragma tzd refuse_call pthread_create`) where the host would call a start routine with pointers of unknown length.
- Kernel: boots on one or two CPUs. The kernel's bounds table has no locking for concurrent access yet.

## Not supported

- Stack traces of other tasks (kernel).
- C++; any language other than C and the `.d` mode.
- Architectures other than x86-64.
- `-ftzd-mpx` is experimental, runs only on CPUs with MPX (Skylake to Comet Lake), and is not measured on real hardware.
- The `.d` extensions beyond `string`, `bool`, `true`, `false`, `null` (classes, contracts, delegates, exceptions) are specified in `SPEC.md` and not implemented.
