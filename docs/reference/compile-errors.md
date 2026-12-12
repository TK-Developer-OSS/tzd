# Reference: compile-time differences

[TzD documentation](../README.md) › Reference › Compile-time differences

C that GCC accepts and TzD refuses. Each entry gives the reason: in every case the code does not say enough for the check to be made, and TzD does not guess.

## Contents

- [The rule](#the-rule)
- [Real addresses](#real-addresses)
- [Declarations](#declarations)
- [Initializers](#initializers)
- [Attributes](#attributes)
- [Atomics and thread-local storage](#atomics-and-thread-local-storage)
- [Function pointers](#function-pointers)
- [Unions](#unions)
- [The host boundary](#the-host-boundary)
- [Write groups and annotations](#write-groups-and-annotations)
- [Builtins](#builtins)
- [Warnings that mark a compromise](#warnings-that-mark-a-compromise)

## The rule

Security is above compatibility. Ambiguous code is a compile error that is fixed by changing the code or by an explicit statement (an annotation or a pragma). It is never fixed by weakening a check, and a construct TzD cannot check is not silently dropped.

## Real addresses

| Source | Error | Way out |
|---|---|---|
| `(T *) 0x1000`, `(T *) n` | an integer made an object pointer is a real address | kernel mode; or the value is a sentinel; or `#pragma tzd integer_in_pointer` if it is not an address at all |
| `(T *) ((long) p & ~15)` | a pointer rebuilt from an integer | `#pragma tzd pointer_via_integer` |

See [Conversions](conversions.md#integers-to-pointers). Tests: `err_real_addr_const`, `err_real_addr_roundtrip`, `err_int_to_ptr_var`, `err_int_to_ptr_const_big`.

## Declarations

| Source | Error | Reason |
|---|---|---|
| a call of an undeclared function | always an error | the guessed `int f()` interface would pass no bounds for pointer arguments and results (`err_implicit_decl`) |
| a weak object **defined** in the unit | refused | the link may pick a strong definition of another size, while pointers made here carry this definition's size (`err_weak_object`) |
| `extern T x[];` used as a pointer | needs the size | the defining unit publishes it; a missing definition is a link error |

## Initializers

GCC warns about these and writes past the object or drops the excess. TzD refuses them.

| Source | Test |
|---|---|
| more initializers than elements: `int a[2] = { 1, 2, 3 };` | `err_init_excess`, `err_init_excess_elided` |
| more initializers than members of a struct | `err_init_struct_excess` |
| a designated index outside the array: `int a[2] = { [5] = 1 };` | `err_init_index` |
| a designator of a member that does not exist | `err_init_unknown_field` |
| a positional initializer after a nested one that leaves the object | `err_init_pos_after_nested` |

C99 designated initializers and compound literals are supported.

## Attributes

Attributes that are hints or diagnostics are accepted and have no effect on the checks. Attributes that change layout or behaviour are implemented or refused, never dropped.

| Attribute | Rule | Test |
|---|---|---|
| an array of a `packed` struct that holds a pointer and whose size is not a multiple of 8 | error: the next element's pointer slot would be misaligned | `err_attr_packed_align` |
| `packed` that puts a pointer member off an 8-byte boundary (not in an array) | compiles today; the slot stops at run time when it is used. Refusing it at compile time is planned (`err_attr_packed_ptr`, `err_attr_packed_nested` are the two known failing tests) | `trap_packed_slot` |
| `packed` on a plain variable | error (GCC ignores it) | `err_attr_packed_scalar` |
| `packed` on a struct without pointers, or whose pointers stay 8-byte aligned | accepted, GCC's layout | `ok_packed_slot_align` |
| `cleanup` on a static variable | error | `err_cleanup_static` |
| `returns_twice` | error without `#pragma tzd returns_twice` | `err_returns_twice` |
| constructor with arguments in a libd unit | error | `err_attr_ctor_args` |

## Atomics and thread-local storage

| Source | Rule | Test |
|---|---|---|
| `_Atomic` | error without `#pragma tzd atomics`; with it, atomic scalars are accepted | `err_atomic` |
| an atomic fetch-and-add on a pointer | error | `err_atomic_ptr_fetch_add` |
| a thread-local object initialized with a non-null pointer | error: each thread gets a copy of the TLS image, but the bounds registered at start-up cover one address | `err_tls_ptr_init` |

An atomic compare-and-swap on a pointer keeps and checks bounds (`trap_atomic_ptr_bounds`).

## Function pointers

| Source | Rule |
|---|---|
| a function cast to a function-pointer type with a different pointer interface | the compiler generates a thunk; where it cannot (a function-pointer variable, a variadic function), error |
| a generic `void (*)(void)` cast to a type with managed pointer parameters without registration | error (`err_fnptr_arity_mptr`) |
| a data pointer stored into a function-pointer member | error unless the member is named by `#pragma tzd fnptr_holds`, and then only for the listed types (`err_fnptr_holds_unlisted`) |

## Unions

- A cast to a union type that holds pointers is refused (`err_union_cast_ptr`): the value would need bounds records that a cast cannot make.

## The host boundary

With `--host`:

- A host function that returns a pointer and has no rule in the compiler's table is an error. There is no default bounds for a pointer that comes from code TzD did not compile.
- A host pointer of unknown length is an error wherever it appears, also inside inline bodies of system headers.

With `--libd` these errors do not exist, because nothing is outside.

## Write groups and annotations

| Source | Error | Test |
|---|---|---|
| a store that names a grouped variable, in a function the group does not name | `F writes V of group G, but the group does not name it` | `err_group_direct_write` |
| a second annotation of a group with different lists | `group G was declared with writer=... onetime=...` | `err_group_writers_differ` |
| an annotation with something between it and its declaration, or with no declaration to apply to | error | `err_annot_gap`, `err_annot_nothing` |
| an unknown key | `unknown or repeated key` | `err_annot_unknown_key` |
| `reach=` without `group=` | error | `err_reach_no_group` |
| a fixed reach that runs past the end of its struct | error | `err_reach_past_struct` |
| the old `#pragma tzd member_reach` / `whole_member` | error: write the annotation | `err_member_reach_pragma_gone` |

All annotation errors: [Annotations: common rules](../annotations/README.md#errors-every-annotation-shares).

## Builtins

- `__builtin_prefetch` does not evaluate its operand, so an operand with a side effect is refused (`err_prefetch_side_effect`).
- `__builtin_memcpy` and the other memory builtins are the checked library functions (`trap_builtin_memcpy`).
- `__builtin_offsetof` works as in GCC.

## Warnings that mark a compromise

A member annotated with a reach makes the compiler print a warning where the address is formed in a function that holds the group:

```
t.c:15:39: warning: tzd: compromise: the address of member 'tag' reaches past the member by annotation (a fixed extent in its struct)
```

It is not an error. It is the record, in the build log, of every place where the program is allowed more than the member's own bounds.
