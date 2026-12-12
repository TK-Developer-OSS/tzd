# Reference: pointers and bounds

[TzD documentation](../README.md) › Reference › Pointers and bounds

## Contents

- [The model](#the-model)
- [Where bounds come from](#where-bounds-come-from)
- [What is checked at an access](#what-is-checked-at-an-access)
- [Pointer arithmetic](#pointer-arithmetic)
- [The address of a member](#the-address-of-a-member)
- [Arrays inside structs and tail arrays](#arrays-inside-structs-and-tail-arrays)
- [Pointers stored in memory](#pointers-stored-in-memory)
- [Bounds cannot be forged](#bounds-cannot-be-forged)
- [Copying memory that holds pointers](#copying-memory-that-holds-pointers)
- [Structs with pointers passed by value](#structs-with-pointers-passed-by-value)
- [The null pointer and pointers without bounds](#the-null-pointer-and-pointers-without-bounds)
- [Narrowing by hand](#narrowing-by-hand)
- [Library functions](#library-functions)

## The model

A pointer value is the record `{ address, base, size }`. `base` and `size` are the bounds: the object the pointer was made from. The compiler passes the record in registers or on the stack like any small struct. In memory a pointer is 8 bytes, as in C, and its bounds are kept by the runtime ([below](#pointers-stored-in-memory)).

The rule that everything else follows from:

> An access through a pointer is allowed only inside the bounds the pointer was made with. Nothing the program does to the address changes the bounds.

## Where bounds come from

| The pointer is made by | Its bounds |
|---|---|
| `&x`, or an array `a` used as a pointer | the whole variable `x` or array `a` |
| a string literal | the literal with its terminating NUL |
| `malloc(n)`, `calloc`, `realloc` | the `n` bytes asked for (not the allocator's rounded size) |
| `&s.f`, `&p->f` | the member `f` only ([below](#the-address-of-a-member)) |
| `&a[i]` | the whole array `a` |
| `alloca(n)`, a variable-length array | the run-time size |
| arithmetic on a pointer, a cast between object pointer types | the bounds of the pointer it came from |
| a function parameter, a function result | the bounds the caller or callee passed with it |
| an integer, in user mode | a compile error; see [Conversions](conversions.md#integers-to-pointers) |
| the address of a function, `&&label` | an address with no bytes: reading through it stops |
| `extern void sym;` (a symbol of type void) | an address with no bytes |
| a register written by an `asm` statement | an address with no bounds |

Tests: `trap_overflow`, `trap_vla`, `trap_alloca`, `trap_fn_as_data`, `trap_label_value_read`, `trap_extern_void`, `trap_asm_out_ptr`, `trap_wide_string`.

## What is checked at an access

For `*p`, `p[i]`, `p->f` and for the implicit accesses of an assignment of a struct, the compiler emits, before the access:

```
address >= base  and  address + sizeof(accessed type) <= base + size
```

If the test fails the program stops at that line ([Run-time stops](stops.md)). The check is on the **access**, not on the pointer: a pointer may be moved outside its object and back (one past the end, or further) as long as it is not used while outside.

Constraints:

- The check covers the whole width of the access. A 4-byte read whose last byte is outside stops.
- Reads are checked like writes.
- There is no way to turn the check off for a pointer, a function or a file.
- An optimizer may remove a check only when it proves the check passes.

## Pointer arithmetic

- `p + n`, `p - n`, `p++`, `&p[n]` move the address. The bounds stay.
- `p - q` gives an integer and is never checked: an integer cannot corrupt memory.
- Comparing pointers compares addresses.
- Arithmetic on `void *` (a GNU extension) keeps the bounds like any other pointer.

```c
char buf[4];
char *p = buf + 10;     /* allowed: no access yet */
p -= 8;                 /* buf + 2 */
*p = 'x';               /* allowed: inside buf */
p[2] = 'y';             /* stops: buf + 4 */
```

Tests: `trap_void_arith`, `trap_overflow_ptr`.

## The address of a member

`&s.f` and `&p->f` give a pointer whose bounds are the member `f`, not the struct.

```c
struct rec { char tag[4]; int secret; };

void fill(struct rec *r)
{
    char *t = r->tag;       /* bounds: 4 bytes */
    t[4] = 1;               /* stops: this is r->secret in GCC */
}
```

This is where TzD is stricter than what C programs often assume. Code that goes from one member into the following ones on purpose (clearing "from this member to the end", C-style inheritance with the base struct as the first member, a header followed by a body) stops unless the member has a declared reach: see [Member reach](../annotations/member-reach.md).

There is no implicit exception:

- A struct member at offset 0 is narrowed like any other (`trap_base_member_unnamed`).
- A last member that is a struct is narrowed to itself (`trap_last_struct_unnamed`).
- A member that is the whole struct (a one-member wrapper) is narrowed to one element (`trap_wrapper_member_unnamed`).

Tests: `trap_member`, `trap_member_addr`, `trap_member_outside`, `trap_nested_member_outside`.

## Arrays inside structs and tail arrays

- An array member used as a pointer has the bounds of that array. An overflow is caught before the next member.
- A flexible array member (`data[]`) or a zero-length array (`data[0]`) at the end of a struct reaches to the end of the allocation the struct is in. It is still bounded by the allocation (`trap_flex`, `trap_fam_zero_oob`).
- A last member declared `data[1]` is a one-element array. The second element is out of bounds (`trap_tail_one_unnamed`) unless the member is annotated `reach=alloc`.

## Pointers stored in memory

A pointer in memory (a global, a struct member, an element of an array, a local whose address is taken) is an 8-byte *slot*. Its bounds are in the runtime's table, keyed by the slot's address.

- **Store**: writes the address into the slot and records `{ address, base, size }` for the slot.
- **Load**: reads the slot and its record. The load stops unless the slot still holds the address the record was made for.

Constraints that follow:

- A pointer slot must be 8-byte aligned. A pointer stored or loaded at an address off an 8-byte boundary stops at run time (`libc2d: pointer slot is not 8-byte aligned`, `trap_packed_slot`). An array of a `packed` type whose pointer slots would be misaligned is a compile error.
- A pointer slot that was never stored as a pointer has no record. Loading it stops ("pointer in memory has no bounds"), except for a slot that holds zero: that is the null pointer.
- An automatic pointer without an initializer is the null pointer. It never picks up bounds from what the stack held before (`trap_uninit_ptr`, `trap_stale_frame`).
- Static initializers that hold pointers are registered before `main` runs.
- A signal handler that loads or stores a pointer slot while its own thread was in the middle of storing to that same slot stops: the slot and its record could disagree.

## Bounds cannot be forged

Writing bytes over a pointer slot does not give the pointer new bounds:

```c
static char buf[8];
static char secret[8] = "s3cr3t";

int main(void)
{
    char *p = buf;
    long *raw = (long *) &p;
    *raw = (long) secret;      /* the slot now holds another address */
    return p[0];               /* stops: the record was made for buf */
}
```

```
tzd: pointer in memory was overwritten by a non-pointer store
```

The same holds for `memset` over a struct with pointers, for a `read()` into it, and for an inline `asm` that changes a pointer register: the address may change, the bounds do not follow (`trap_forge`, `trap_asm_bounds`).

## Copying memory that holds pointers

- Assigning a struct copies its bytes and the records of its pointer members (`trap_copy_bounds`).
- `memcpy`, `memmove` and `realloc` of the runtime move the records with the bytes. `memset` drops them.
- `qsort` of the runtime moves records when it swaps elements.
- A copy made by code that is not compiled by TzD and not one of the runtime's functions moves bytes only. The pointers in the copy have no record, and loading one stops.
- A byte buffer that receives copies of memory holding pointers must keep the slots 8-byte aligned (`#pragma tzd align_member`, [Pragmas](pragmas.md#align_member)).

## Structs with pointers passed by value

A struct that contains pointers can be passed and returned by value. The pointers inside keep their bounds in the callee and in the caller (`trap_struct_byval`).

## The null pointer and pointers without bounds

- The null pointer has no bytes. Any access through it stops with a message (not a SIGSEGV).
- `((T *) 0)->f` used for its address (the `offsetof` idiom) is a constant and is allowed; reading it stops (`trap_null_const`).
- A small integer constant cast to a pointer in the first page (`(void *) -1`, `MAP_FAILED`, markers such as `(char *) 1`) is a *sentinel*: it can be stored, compared and passed, and reaches no bytes (`trap_sentinel_deref`).
- A pointer without bounds can be copied, compared and passed like any pointer. Only an access through it stops.

## Narrowing by hand

`__tzd_narrow(p, n)` returns `p` with the bounds `[p, p+n)`. It stops unless those bounds lie inside the bounds `p` already has: it can only narrow (`trap_narrow_widen`, `trap_narrow_overflow`).

An allocator that carves many objects out of one block uses it to give each object its own bounds. Without it, TzD sees the whole block as one object and an overflow from one part into the next is in bounds ([Limits](limits.md#internal-pools)).

## Library functions

The string and memory functions of the runtime take pointers with their bounds and check every access they make: `strcpy` stops at the end of the destination, `memchr` does not read past the source (`trap_memchr_past`), `sprintf` stops at the destination's bounds, `%n` stops.

Functions with a buffer and a length (`read`, `fgets`, `fread`, `snprintf`, `strftime`, ...) check the length against the buffer's bounds before the host is called.
