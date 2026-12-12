# Reference: conversions

[TzD documentation](../README.md) › Reference › Conversions

## Contents

- [The principle](#the-principle)
- [Integers to pointers](#integers-to-pointers)
- [Pointers to integers and back](#pointers-to-integers-and-back)
- [Sentinels](#sentinels)
- [Integers carried in a void pointer](#integers-carried-in-a-void-pointer)
- [Casts between object pointer types](#casts-between-object-pointer-types)
- [void pointers](#void-pointers)
- [Function pointers](#function-pointers)
- [Unions that hold pointers](#unions-that-hold-pointers)
- [Inline assembly](#inline-assembly)
- [Variable arguments](#variable-arguments)

## The principle

A conversion may change the type of a pointer. It never creates bounds. Bounds come only from an object ([Pointers and bounds](pointers.md#where-bounds-come-from)), so every conversion either keeps the bounds of the pointer it starts from, or yields a pointer that reaches no bytes, or is refused.

## Integers to pointers

An integer made an object pointer is a *real address*: it names memory without saying which object. Outside [kernel mode](kernel-mode.md) this is a compile error.

```c
char *a = (char *) 0xb8000;          /* error: a real address */
char *b = (char *) n;                /* error: a computed integer */
```

What is allowed:

| Form | Result |
|---|---|
| `(T *) 0`, `NULL` | the null pointer |
| a constant in the first page or all-ones (`(void *) -1`, `(char *) 1`) | a [sentinel](#sentinels) |
| an integer cast to `void *` | an [integer carried in a pointer](#integers-carried-in-a-void-pointer) |
| the operand of `sizeof` or `typeof` | not evaluated, allowed |
| in a unit with `#pragma tzd integer_in_pointer`: an explicit cast of a computed integer to an object pointer type | a value with no object behind it; any access through it stops |
| in kernel mode | bounds looked up by the kernel runtime |

Tests: `err_real_addr_const`, `err_int_to_ptr_var`, `err_int_to_ptr_const_big`, `trap_integer_in_pointer`.

In `.d` files implicit conversion between integers and pointers is an error as well (`err_d_ptr_from_int`, `err_d_int_from_null`).

## Pointers to integers and back

`(long) p` is allowed: an integer cannot corrupt memory. The way back is the question.

```c
p = (char *) (((unsigned long) p + 15) & ~15UL);    /* error by default */
```

The cast back is a compile error, because the code does not say that the integer is still that pointer. A unit that does this on purpose (aligning a pointer, tag bits in the low bits) says so:

```c
#pragma tzd pointer_via_integer
```

With the pragma, a pointer rebuilt **inside one expression** from an integer that was made from one pointer (a cast, then `+ - & | ^` with plain integers, then a cast back) is that pointer moved: it keeps the bounds of the pointer it came from, and an access is checked against them as before (`trap_ptr_int_roundtrip`).

Constraint: the pragma does not follow an integer through a variable. `long v = (long) p; ... q = (char *) v;` stays an error.

## Sentinels

A constant that cannot be an object's address is a marker, not an address: all-ones (`MAP_FAILED`, `SIG_ERR`), or a small constant in the first page. It can be stored, compared, passed and returned. It reaches no bytes: any access through it stops (`trap_sentinel_deref`).

A constant beyond the first page is an address and is refused.

## Integers carried in a void pointer

`(void *) n` is allowed everywhere: C programs pass small integers through `void *` parameters (thread arguments, callbacks). The value can be stored, compared and cast back to an integer. It has no object behind it; an access through it stops (`trap_int_in_void_ptr_deref`).

## Casts between object pointer types

`(T *) p` keeps the address and the bounds of `p`. The next access is checked with the size of `T`:

```c
char buf[6];
int *ip = (int *) buf;
ip[0] = 1;              /* allowed: bytes 0..3 */
ip[1] = 2;              /* stops: bytes 4..7, buf has 6 */
```

A cast does not widen. Casting the address of a member back to the struct type (`(struct derived *) base_ptr`) gives a pointer that still has the member's bounds, unless the member has a declared reach and the function holds its group ([Member reach](../annotations/member-reach.md#going-back-to-the-enclosing-object)).

## void pointers

- A `void *` carries bounds like any pointer. Converting to and from `void *` keeps them.
- `memcpy`-style functions that take `void *` check both ranges against the bounds.
- In kernel mode the whole-program search cannot follow a pointer of a group's memory through a `void *` struct member. Such a place must be stated ([kept=](../annotations/kept.md)).

## Function pointers

- A function pointer holds a code address. It has no bytes: reading or writing through `(void *) fn` stops (`trap_fn_as_data`).
- Calling through a function pointer of the type the function was defined with is an ordinary call.
- **Casting a function to another function type** changes how its pointer arguments are passed. The compiler generates a thunk where it can. Where it cannot (a cast of a function-pointer *variable*, variadic functions), it is a compile error.
- A generic function pointer (`void (*)(void)`) that is cast back and called is checked against the interface it was registered with; a different interface stops (`trap_fncast_wrong`). A generic pointer made a function pointer with managed pointer parameters without that registration is a compile error (`err_fnptr_arity_mptr`).
- A function-pointer member that also holds data pointers (a keymap entry that is a function, a child keymap or a string) must say so: `#pragma tzd fnptr_holds` ([Pragmas](pragmas.md#fnptr_holds)). Reading the member back as the wrong type stops.

## Unions that hold pointers

A union with a pointer member and a non-pointer member shares bytes between them. The bounds record of the slot is valid only while the pointer member is the one that was stored.

```c
typedef union { int dest; WORD *filename; } REDIR;

r->redirectee.dest = 10;
WORD *p = r->redirectee.filename;     /* stops at the read */
```

- Reading the pointer member while it holds another member's bytes stops at the read (`trap_union_ptr_unannotated`).
- A program that reads first and decides later names the member: `#pragma tzd lazy_pointer TYPE.FIELD`. The read then gives a pointer without bounds; using it still stops ([Pragmas](pragmas.md#lazy_pointer)).
- A cast to a union type that holds pointers is a compile error (`err_union_cast_ptr`).

## Inline assembly

- An `asm` statement that changes a pointer register changes the address. The bounds stay those the pointer had (`trap_asm_bounds`).
- A register output of an `asm` into a fresh pointer gives an address with no bounds; an access through it stops (`trap_asm_out_ptr`). In kernel mode the kernel runtime looks the address up.
- Functions written entirely in assembly are outside the checks. They are listed with `-ftzd-native=` so that calls to them use the native calling convention.

## Variable arguments

`va_list` stays native. The format functions of the runtime check every byte they write against the destination's bounds; `%n` stops.
