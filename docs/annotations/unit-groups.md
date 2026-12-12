# Annotation: the unit of the lists

[TzD documentation](../README.md) › [Annotations](README.md) › The unit of the lists

```c
// @tzd unit=groups
```

Kernel mode only (`-ftzd-kernel`).

## Contents

- [Purpose](#purpose)
- [Form](#form)
- [What it does](#what-it-does)
- [Example](#example)
- [What the other units carry](#what-the-other-units-carry)
- [Variation: user programs have no such unit](#variation-user-programs-have-no-such-unit)
- [Constraints](#constraints)
- [Errors](#errors)

## Purpose

In a user program every unit that annotates a group carries the group's lists, and the link compares them. A kernel has thousands of units and one header with all the lists, given to every unit. If every unit carried every list, a change of one list would mean recompiling the whole kernel.

`unit=groups` marks the **one** translation unit that carries the lists for the whole kernel. A list then changes in one place, and the other units stay as they were compiled.

## Form

```
// @tzd unit=groups
```

No other key. It applies where it stands, to the unit it is in.

## What it does

In the unit marked this way the compiler emits:

- the lists of every group (`writer=`, `onetime=`),
- the table of [kernel memory](kernel-memory.md) (`memory=` lines), with `fields=` turned into byte ranges of each object,
- the [stated stops](kept.md) (`kept=` lines), after checking that each named member is an untyped pointer.

The unit includes the kernel headers that define the types the lines name, so that `fields=TYPE.FIRST..LAST` can be laid out with the kernel's own configuration.

The kernel runtime tests for the unit at boot. A kernel built without it has no groups; the tables are empty and the group checks are off.

## Example

```c
/* tzd_groups.c: the one unit that carries the lists.  */
// @tzd unit=groups

#include <linux/cred.h>
#include <linux/sched.h>
#include <linux/fs.h>
/* ... the headers of every type named by a fields= or kept= line ... */
```

The lines themselves are in the header given to every unit:

```c
/* tzd-kernel-groups.h, given with -include to every unit of the kernel */
// @tzd memory=pagecache group=pagecache writer=... onetime=...
// @tzd memory=slab:cred fields=cred.uid..group_info group=cred_identity writer=... onetime=...
// @tzd variable=mmap_min_addr group=kernel_settings writer=... onetime=...
// @tzd kept=ctl_table.data group=kernel_settings
```

## What the other units carry

Every other unit reads the same header and uses it for one thing: to know which of **its own functions** a list names. Those functions get their names compiled in (so the run-time check can recognize them) and tell the runtime who makes each of their calls ([how the caller is known](onetime.md#how-the-caller-is-known)).

Consequence for rebuilding after a list changes:

| Change | Recompile |
|---|---|
| a name added to a list, for a function that already had a name | the unit of the lists |
| a name added for a function that had none | the unit of the lists, and the units that define that function |
| a function of a header newly named | every unit that uses the header's function |
| a `fields=` range changed | the unit of the lists |

A full build confirms the result in every case.

## Variation: user programs have no such unit

Outside kernel mode `unit=groups` is an error. In a user program each unit that annotates a group emits the group's lists, `bin/tzd` compares them at link time, and the runtime compares them again at start-up ([One group, one list](README.md#one-group-one-list)).

## Constraints

- Kernel mode only.
- Exactly one unit of the kernel carries it.
- The unit must see the complete definition of every type named by a `fields=` or `kept=` line. A missing header is a compile error naming the line.
- The lines are still read by every unit (to name functions); only the tables are emitted once.

## Errors

| Message | Cause |
|---|---|
| `a @tzd unit= annotation is unit=groups, in kernel mode` | another value, another key next to it, or a user program |
| `... knows no complete struct or union with these members ...` | the unit lacks the header of a type that a `fields=` line names |
