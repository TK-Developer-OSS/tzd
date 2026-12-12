# TzD documentation

[日本語](jp/README.md)

TzD is a C compiler front end on GCC 14.4 that gives every pointer its bounds and stops the program at the first access the rules do not allow. These pages describe what the compiler and its runtime do, rule by rule.

## Contents

- [Which version these pages describe](#which-version-these-pages-describe)
- [Prologue](#prologue)
- [Reference](#reference)
- [Annotations](#annotations)
- [Other documents](#other-documents)
- [How to read the pages](#how-to-read-the-pages)

## Which version these pages describe

These pages describe the development tree as of 2026-12-12. The source snapshot in this repository can be older than the pages: the write groups, the `onetime=` permission, the member reach checked at run time and the kernel-mode groups were written after the snapshot of 2026-11-29. Where a rule is experimental, provisional or not implemented, the page says so.

TzD is a research prototype. Do not treat it as proven safe, and do not use it in production.

## Prologue

- [How TzD differs from GCC](prologue.md): the same C source, compiled by both, and where the two part ways.

## Reference

| Page | What it covers |
|---|---|
| [Driver and options](reference/driver.md) | `bin/tzd`, the language modes, the C library choices, the `-ftzd-*` options, `bin/tzd-flow` |
| [Pointers and bounds](reference/pointers.md) | what a pointer is, where its bounds come from, what is checked at an access |
| [Lifetime and wiping](reference/lifetime.md) | freed memory, ended locals, memory never written, what is overwritten on release |
| [Conversions](reference/conversions.md) | integers and pointers, `void *`, function pointers, unions, assembly |
| [Compile-time differences](reference/compile-errors.md) | C that GCC accepts and TzD refuses, and why |
| [Run-time stops](reference/stops.md) | every way a program stops, the messages, how to read them |
| [Pragmas](reference/pragmas.md) | `#pragma tzd ...`: the stated exceptions |
| [Kernel mode](reference/kernel-mode.md) | `-ftzd-kernel`: real addresses, the kernel runtime, groups in the kernel |
| [Limits](reference/limits.md) | what TzD does not check |

## Annotations

An annotation is a comment, `// @tzd key=value ...`. One page per pattern; the variations of a pattern are on its page.

| Page | Pattern |
|---|---|
| [Annotations: common rules](annotations/README.md) | syntax, placement, names, the errors every annotation shares |
| [Write group](annotations/group-writer.md) | `// @tzd group=G writer=N1,N2` on a variable or a member: the data is in group `G`; the functions of groups `N1`, `N2` may write it |
| [Group names of functions](annotations/function-names.md) | `// @tzd group=N1,N2` on a function: the function is in groups `N1`, `N2`, the names a `writer=` or `onetime=` list holds |
| [Permission for one call](annotations/onetime.md) | `onetime=M1,M2`: the functions of groups `M1`, `M2` are general functions that work for a writer |
| [Member reach](annotations/member-reach.md) | `reach=LIMIT` on a struct member: going past a member, up to a stated limit |
| [Kernel memory](annotations/kernel-memory.md) | `// @tzd memory=NAME group=G` (kernel mode): page cache, page tables, slab objects |
| [Stated stops of the search](annotations/kept.md) | `// @tzd kept=TYPE.FIELD group=G` (kernel mode, provisional) |
| [The unit of the lists](annotations/unit-groups.md) | `// @tzd unit=groups` (kernel mode) |

## Other documents

- [Do not give up on hardware bounds checking](appeal-hardware-bounds.md): an appeal for hardware support, with what the software checks cost.
- [SPEC.md](../SPEC.md): the concept specification of the language (v0.1 draft; much of it is not implemented).
- [README](../README.md): the project, its goals, cautions and changelog.

## How to read the pages

- "Stops" means the program ends at that statement with a message and exit status 134 (in the kernel: a panic). There is no continuing and no fallback.
- "Compile error" means no object file is produced.
- "Holds a group" means: the function is named in the group's `writer=` list, or it is named in the `onetime=` list and is running in a call made by a function that holds the group.
- Examples are complete programs unless they say otherwise. The names of the tests that pin a rule down are given in `code font`; they live in `tests/`.
