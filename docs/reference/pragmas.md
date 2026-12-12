# Reference: pragmas

[TzD documentation](../README.md) › Reference › Pragmas

## Contents

- [What a pragma is for](#what-a-pragma-is-for)
- [Where pragmas are written](#where-pragmas-are-written)
- [Summary](#summary)
- [atomics](#atomics)
- [returns_twice](#returns_twice)
- [lazy_pointer](#lazy_pointer)
- [align_member](#align_member)
- [fnptr_holds](#fnptr_holds)
- [integer_in_pointer](#integer_in_pointer)
- [pointer_via_integer](#pointer_via_integer)
- [arg_block](#arg_block)
- [refuse_call](#refuse_call)
- [managed_override](#managed_override)
- [stack_reader](#stack_reader)
- [libd](#libd)
- [Pragmas that are gone](#pragmas-that-are-gone)

## What a pragma is for

`#pragma tzd NAME ...` states one explicit, auditable exception for the unit that contains it. The default stays strict: code that needs an exception does not compile, or stops, until the pragma is written. A pragma never turns a check off in general; each one changes a single, named rule, and most of them leave the access check itself in place.

Pragmas differ from [annotations](../annotations/README.md): an annotation is a comment and states who may write or how far a member reaches; a pragma is a directive and adjusts how the compiler treats one construct.

## Where pragmas are written

- In the source file, before the code they concern.
- Or, for software that is compiled as it is, in a small header given to every unit with `-include`. The builds of bash, OpenSSL, OpenSSH, BusyBox and the kernel keep theirs in `tests/*/tzd-*.h`. Those files are the complete list of exceptions a build makes.

A pragma applies to its translation unit. A malformed pragma is a compile error.

## Summary

| Pragma | Changes | The check that remains |
|---|---|---|
| `atomics` | accepts `_Atomic` scalars | all |
| `returns_twice` | accepts the `returns_twice` attribute | all |
| `lazy_pointer TYPE.FIELD` | reading the named pointer member while it holds other bytes gives a pointer without bounds | any access through it stops |
| `align_member TYPE.FIELD N` | aligns the member to N bytes | all |
| `fnptr_holds TYPE.FIELD T1 ...` | the function-pointer member may hold pointers to the listed types | the type is checked when read back |
| `integer_in_pointer` | a computed integer cast to a pointer type is a value, not an address | any access through it stops |
| `pointer_via_integer` | pointer → integer → pointer in one expression keeps the bounds | the bounds are checked as before |
| `arg_block` | the argument and environment strings are one object | the bounds of the whole block |
| `refuse_call F N` | calls of F do not happen and yield N | — |
| `managed_override F ...` | F, declared by system headers, is defined by the program in Managed C | all |
| `stack_reader F ...` | (kernel) F may read words of the running task's stack out of bounds, from a copy | no write is possible |
| `libd` | the unit is built on libd | all |

## atomics

```c
#pragma tzd atomics
```

Without it `_Atomic` is a compile error. With it, atomic scalars are accepted.

Pointers: atomic load, store, exchange and compare-exchange on a pointer slot go through the bounds table, so the pointer read back has the bounds it was stored with (`trap_atomic_ptr_bounds`). Atomic arithmetic on a pointer slot (`__atomic_fetch_add`) is refused (`err_atomic_ptr_fetch_add`).

## returns_twice

```c
#pragma tzd returns_twice
```

Accepts the `returns_twice` attribute (the `setjmp` family). Without it the attribute is a compile error: it is not silently dropped.

## lazy_pointer

```c
#pragma tzd lazy_pointer REDIR.filename
```

`TYPE` is a struct or union tag or typedef name, `FIELD` a pointer member.

- Default: reading a pointer member that was not stored as a pointer stops at the read.
- With the pragma: such a read of the named member gives a pointer **without bounds** instead of stopping. The program can compare it or throw it away. Any access through it stops (`trap_lazy_pointer_use`, `trap_lazy_struct_member_use`).

For unions whose program reads the pointer member first and decides by another field afterwards, and for struct members read before they are set. Other loads stay strict.

## align_member

```c
#pragma tzd align_member SAVED_VAR.desired_setting 8
```

Aligns member `FIELD` of `TYPE` to N bytes (a power of 2, at most 64), as `__attribute__((aligned(N)))` on the member would.

For a byte buffer that receives copies of memory holding pointers: the copied slots must stay 8-byte aligned to keep their bounds records. Without it the restored pointer has no record and its load stops (`trap_align_member_missing`).

Constraint: it changes the layout of the struct. Every unit that uses the type must see the pragma.

## fnptr_holds

```c
#pragma tzd fnptr_holds KEYMAP_ENTRY.function KEYMAP_ENTRY char
```

The function-pointer member `FIELD` of `TYPE` may also hold pointers to the listed types (struct tags, typedef names or `char`), cast to the function-pointer type.

- Storing a data pointer of a listed type records its bounds and its type.
- Reading the member back as a `T *` checks the type: another type stops (`trap_fnptr_holds_wrong_type`); a function read as data stops (`trap_fnptr_holds_function`).
- Storing a pointer to a type that is not listed is a compile error (`err_fnptr_holds_unlisted`).

## integer_in_pointer

```c
#pragma tzd integer_in_pointer
```

In this unit an explicit cast of a computed integer to an object pointer type is an integer carried in a pointer-typed slot, not an address. It can be stored, compared and cast back. Any access through it stops (`trap_integer_in_pointer`).

For code that keeps offsets in pointer-typed members until the data has its final place, then adds the base back. Without the pragma such a cast is a compile error.

## pointer_via_integer

```c
#pragma tzd pointer_via_integer
```

In this unit a pointer rebuilt, inside one expression, from an integer that was made from one pointer (a cast, then `+ - & | ^` with plain integers, then a cast back) is that pointer moved. It keeps the bounds of the pointer it came from; an access is checked against them (`trap_ptr_int_roundtrip`).

For aligning a pointer and for tag bits in a pointer's low bits.

Constraints:

- Exactly one pointer goes in. An expression that mixes two pointers is refused.
- It does not follow an integer through a variable.

## arg_block

```c
#pragma tzd arg_block
```

Program-wide. The kernel hands a program its argument strings and environment strings back to back. By default each string is its own object. With the pragma the start-up gives adjacent strings the bounds of the whole run, for programs that overwrite the block to change their title (`setproctitle`).

Without it the same write stops at the end of `argv[0]` (`trap_arg_block_off`). With it, a write past the end of the block still stops (`trap_arg_block_end`). User programs only.

## refuse_call

```c
#pragma tzd refuse_call pthread_create 11
```

A call of the named function does not happen. Its arguments are evaluated and the call yields the integer N.

For services the runtime cannot give safely. The example refuses thread creation with `EAGAIN`, which callers handle as "no more threads".

## managed_override

```c
#pragma tzd managed_override error error_at_line
```

The named libc functions are defined by the program itself in Managed C (a portability library that replaces the host's). Every declaration of them, also the system header's, takes the managed calling convention, so callers and the definition agree. `--host` builds only.

## stack_reader

```c
#pragma tzd stack_reader unwind_next_frame
```

Kernel mode. In the named functions (the stack unwinder's) reading a word through a pointer that is out of its bounds is allowed when the word lies in a kernel stack of the running task. The runtime hands back the address of a private copy, so nothing can be written to the stack this way.

## libd

```c
#pragma tzd libd
```

The unit is built on libd, the C library compiled by `cc1tzd`. There is no host library behind it: `environ`, `stdin`, `optarg` and the like are ordinary Managed C objects. `bin/tzd --libd` puts the pragma first in every unit; it is not written by hand.

## Pragmas that are gone

`#pragma tzd member_reach` and `#pragma tzd whole_member` were replaced by the annotation `// @tzd member=TYPE.FIELD group=G writer=... reach=LIMIT`. Using them is a compile error that says so. The difference is that the annotation names who may use the reach: see [Member reach](../annotations/member-reach.md).
