# Prologue: how TzD differs from GCC

[TzD documentation](README.md) › Prologue

TzD accepts C source almost as it is and compiles it with GCC's optimizers and code generators. What it changes is the meaning of a pointer. This page walks through the differences a C programmer meets, in the order they are usually met.

## Contents

- [What stays the same](#what-stays-the-same)
- [What a pointer is](#what-a-pointer-is)
- [One program, two compilers](#one-program-two-compilers)
- [Differences at run time](#differences-at-run-time)
- [Differences at compile time](#differences-at-compile-time)
- [Differences at link time](#differences-at-link-time)
- [Things C cannot say, and TzD lets you say](#things-c-cannot-say-and-tzd-lets-you-say)
- [What it costs](#what-it-costs)
- [Summary table](#summary-table)

## What stays the same

- **The language.** `.c` files are C: functions, structs, unions, arrays, function pointers, the preprocessor, GNU extensions that existing software uses (statement expressions, designated initializers, `typeof`, inline assembly).
- **The layout.** `sizeof(char *)` is 8. Struct sizes, member offsets and alignment are those of GCC on x86-64. A struct written to a file or shared with other code has the same bytes.
- **The back end.** TzD is a GCC 14.4 language front end, `cc1tzd`. After parsing, the program goes through the same GIMPLE optimizers and the same x86-64 code generator as C compiled by GCC. `-O2`, `-g` and the usual options work.
- **The tools.** Object files are ordinary ELF objects. `ld`, `ar`, `gdb`, `objdump` and `make` work on them.

What is not the same: `cc1tzd` does not share GCC's C parser. It has its own lexer boundary and parser, and it lowers every pointer operation itself. The differences below come from there.

## What a pointer is

In GCC a pointer is an address. In TzD a pointer is an address **and the bounds of the object it was made from**: the start and the size of that object.

- A pointer held in a local variable or passed as an argument is carried as three words: address, base, size.
- A pointer stored in memory occupies 8 bytes, as in C. Its bounds are kept in a table of the runtime, keyed by the address of those 8 bytes (the *slot*).
- Arithmetic moves the address only. The bounds never change by arithmetic.
- Every access through a pointer (`*p`, `p[i]`, `p->f`) is checked against the bounds before it happens.

Details: [Pointers and bounds](reference/pointers.md).

## One program, two compilers

```c
#include <stdio.h>
#include <string.h>

struct account {
    char name[8];
    int  admin;
};

int main(void)
{
    struct account a = { "", 0 };
    strcpy(a.name, "0123456789ab");   /* 13 bytes into an 8-byte member */
    printf("admin=%d\n", a.admin);
    return 0;
}
```

- **GCC (`-O0`, no fortify):** prints a non-zero `admin`. The copy ran over `name` into the next member. Nothing reported it.
- **TzD:** stops inside `strcpy` before a byte is copied, with exit status 134:

  ```
  tzd/string.c:30: tzd: out-of-bounds pointer access
    access : 0x00007fff36f0da54, 13 bytes
    object : 0x00007fff36f0da54 .. 0x00007fff36f0da5c (8 bytes)
    where  : offset 0 in the object; the access runs 5 bytes past its end
  ```

  The object in the message is the member `name`, 8 bytes, not the struct: the address of a member has the member's bounds.

The same holds for the heap, for globals, for a pointer handed through ten functions and stored in a list in between: the bounds travel with the pointer.

## Differences at run time

Each line is something a GCC-built program does silently, or crashes on later, and a TzD-built program stops at.

| The program does this | GCC | TzD |
|---|---|---|
| Reads or writes outside the object a pointer was made from | undefined: often corrupts or leaks neighbours | stops at the access |
| Goes from one struct member into the next through the member's address | works, silently | stops ([member bounds](reference/pointers.md#the-address-of-a-member)) |
| Uses heap memory after `free` | reads whatever is there now | stops: "use of freed heap memory" |
| Frees a block twice, or frees memory that is not from `malloc` | corrupts the allocator | stops |
| Reads heap memory that was never written | returns old contents | stops |
| Uses a pointer to a local after its block ended (kept in memory) | reads a dead frame | stops at the load of the pointer |
| Overwrites the bytes of a stored pointer with data, then uses the pointer | follows the forged address | stops at the load of the pointer |
| Reads a pointer member of a union while another member is set | follows whatever the bytes are | stops at the read |
| Calls a function pointer that was cast from another interface | calls it | stops at the check of the interface |
| Dereferences the null pointer | SIGSEGV | stops with a message |
| A function writes shared data that it is not a stated writer of | not a concept in C | stops, if the data has a [write group](annotations/group-writer.md) |

Two more differences have no GCC column, because GCC does not do them at all:

- **Freed addresses are not handed out again.** A pointer to a freed block can never come to point at a new, live object.
- **Memory that is given up is overwritten.** Freed blocks, locals at the end of their block and parameters at return are overwritten and their pointer bounds are dropped. See [Lifetime and wiping](reference/lifetime.md).

A stop is the normal, intended outcome of a violation. The program ends with exit status 134. There is no handler to continue and no unchecked mode to fall back to.

## Differences at compile time

TzD refuses some C that GCC accepts, when the code does not say enough for a check to be made. The rule is: ambiguous code is a compile error to be fixed by the code or by an explicit statement, not something to guess at.

| Source | GCC | TzD |
|---|---|---|
| `char *p = (char *) 0x1000;` | compiles | error outside [kernel mode](reference/kernel-mode.md): an integer made a pointer is a real address |
| `p = (char *) ((long) p & ~15);` | compiles | error, unless the unit says `#pragma tzd pointer_via_integer` |
| Call of an undeclared function | warning or error by dialect | always an error |
| `int a[2] = { 1, 2, 3 };` | warning | error |
| an array of a `packed` struct whose pointer members would not be 8-byte aligned | compiles | error: a pointer slot must be 8-byte aligned |
| `_Atomic int x;` | compiles | error, unless `#pragma tzd atomics` |
| A weak object defined in the unit | compiles | error: the link could pick a definition of another size |
| A host function that returns a pointer of unknown length | compiles | error: there is no default bounds |

Details and the full list: [Compile-time differences](reference/compile-errors.md), [Conversions](reference/conversions.md).

Existing software mostly compiles unchanged. Where it does not, the change is one of: an annotation in a comment, a `#pragma tzd` line in a header given with `-include`, or (the last resort) a small patch. bash 5.3 builds with no source change.

## Differences at link time

`bin/tzd` checks the finished program and removes it when a rule is broken:

- A write group has one list of names in the whole program. Units that give different lists do not link.
- A name in a list is unique in the program.
- A function that can reach past a struct member, or (in kernel mode) store into grouped memory, must be named by the group. `bin/tzd-flow` searches the whole program for such functions before it ever runs. Where the search cannot follow a pointer, the link fails until an annotation states what is meant.

GCC has no counterpart: its link step does not know what the program's pointers do.

## Things C cannot say, and TzD lets you say

C source does not record who may write a piece of memory, or that a function may go past a member on purpose. TzD adds [annotations](annotations/README.md) for these, written as comments so that every other compiler still sees plain C:

```c
// @tzd group=filecache writer=cache_fill onetime=memcpy
static struct page cached;
```

From here on, a store into `cached` by any function other than `cache_fill` (or `memcpy` while it works for `cache_fill`) stops the program, although the store is in bounds, the memory is live, and the pointer is valid. The other checks ask *may this pointer touch this memory*; a write group asks *may this function*.

## What it costs

- **Speed.** Pointer-heavy code runs about 20 times slower than the GCC build (measured 2026-11-17). Every access is checked in software, and every pointer load and store goes through the bounds table.
- **Memory.** The bounds table and the rule that addresses are never reused cost address space and memory. A long-running program can use them up and stop.
- **Strictness.** Some programs need annotations or pragmas before they build or run.

TzD accepts these costs on purpose: make everything fail safe first, then see how far hardware support can make it fast.

## Summary table

| | GCC | TzD |
|---|---|---|
| Front end | GCC's C parser (`cc1`) | its own parser (`cc1tzd`) |
| Optimizers, code generator | GCC 14.4 | the same |
| Pointer | an address | an address with the bounds of its object |
| `sizeof(void *)`, struct layout | x86-64 ABI | the same |
| Out-of-bounds access | undefined behaviour | stops |
| Use after free, double free | undefined behaviour | stops |
| Freed address reused | yes | no |
| Released memory | left as it is | overwritten |
| Integer to pointer | allowed | compile error outside kernel mode |
| Who may write shared data | cannot be stated | write groups, checked at run time |
| Outcome of a violation | anything | exit status 134 at the statement |
| C library | glibc | libc2d in front of the host library, or libd (musl compiled by TzD) |
