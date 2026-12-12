# Reference: lifetime and wiping

[TzD documentation](../README.md) › Reference › Lifetime and wiping

## Contents

- [The three rules](#the-three-rules)
- [Heap: use after free](#heap-use-after-free)
- [Heap: double free and foreign free](#heap-double-free-and-foreign-free)
- [Heap: memory never written](#heap-memory-never-written)
- [Addresses are not reused](#addresses-are-not-reused)
- [Locals: pointers to an ended block](#locals-pointers-to-an-ended-block)
- [Wiping on release](#wiping-on-release)
- [Allocators of the program](#allocators-of-the-program)
- [Gaps](#gaps)

## The three rules

1. Memory that was freed is never used again: an access through an old pointer stops, and the address is not given to a new object.
2. Memory that was never written is not read (heap).
3. Memory that is given up is overwritten, and the bounds of the pointers it held are dropped.

Bounds checking answers *where* a pointer may reach. These rules answer *when*.

## Heap: use after free

The heap is one region with a map of two bits for every 16 bytes: whether the bytes belong to a live block, and whether they were ever written.

```c
struct s { int a, b; };

int main(void)
{
    struct s *keep = malloc(sizeof *keep);
    keep->a = 1;
    free(keep);
    return keep->a;         /* stops */
}
```

```
t.c:8: tzd: use of freed heap memory
  access : 0x000068391f400000, 4 bytes
  object : 0x000068391f400000 .. 0x000068391f400008 (8 bytes)
  where  : offset 0 in the object
```

Rules:

- A read or a write through a pointer to a freed block stops, also while the page still holds live neighbours.
- The library functions check the same map: `memcpy` from or to a freed block stops (`trap_uaf_memcpy`).
- A pointer kept across a `realloc` that moved the block points to freed memory: using it stops.
- The pointer itself may still be copied and compared. Only the access stops.

Tests: `trap_uaf_read`, `trap_uaf_write`, `trap_uaf_memcpy`.

## Heap: double free and foreign free

| Call | Result |
|---|---|
| `free(p)` twice | the second call stops |
| `free(p + 4)` (inside a block) | stops: `libc2d: free of a pointer that is not the allocation start` |
| `free(&local)`, `free(global)` | stops |
| `free(NULL)` | allowed, as in C |

```
libc2d: free of memory that is not a live allocation (freed already, or not from malloc)
```

Tests: `trap_double_free`, `trap_free_inside_slot`, `trap_free_not_heap`, `trap_free_twice_slot`.

## Heap: memory never written

Reading heap bytes that were never written stops:

```c
char *reply = malloc(64);
memcpy(reply, "OK-header-16byte", 16);
return reply[32];           /* stops: never written */
```

```
libc2d: read of heap memory that was never written
```

Rules:

- `calloc` writes the block; all of it is readable.
- `memcpy`, `realloc` and struct assignment carry the "written" bit with the bytes instead of reading: copying a struct with unset padding or unset members is allowed, and the copy's unset parts stay unset.
- A pointer member that was never set stops at the read of the member (`trap_struct_member_unset`, `trap_uninit_heap_ptr`).
- The rule is for the heap. Locals are covered by [wiping](#wiping-on-release) and by the rule that an uninitialized automatic pointer is null.

Tests: `trap_uninit_heap_read`, `trap_uninit_heap_ptr`.

## Addresses are not reused

A freed block's address range is not handed out again by `malloc`. A stale pointer therefore can never come to point at a new live object of the same or another type, which is what makes use-after-free exploitable in ordinary C.

Cost: a long-running program that allocates and frees keeps using new address space and new entries of the runtime's tables. When they run out the program stops. This is a known limit of the prototype ([Limits](limits.md#resource-limits)).

## Locals: pointers to an ended block

When a block ends, its locals are released. A pointer to such a local that is **stored in memory** is marked, and the next load of it stops:

```c
static void make(char **out)
{
    char buf[16];
    buf[0] = 'h';
    *out = buf;             /* the address of a local leaves the function */
}

int main(void)
{
    char *p = 0;
    make(&p);
    return p[0];            /* stops at the load of p */
}
```

```
tzd: pointer in memory points to a local whose block has ended (CWE-562)
```

The same rule covers compound literals (block lifetime) and the values of statement expressions (`trap_compound_literal_scope`, `trap_stmtexpr_stale`).

Tests: `trap_dangling_local_slot`, `trap_stale_frame`.

## Wiping on release

Memory that is given up is overwritten and the bounds records of the pointer slots in it are dropped.

| What is released | When |
|---|---|
| a heap block | `free`, and the old block of a `realloc` that moved |
| locals, parameters, compound literals | the end of their block |
| a part of a program's own pool | when its allocator calls `__tzd_wipe` |

Consequences:

- Data left in a dead stack frame or a freed block cannot be read back later, by a bug or on purpose.
- A pointer slot in wiped memory has no record: loading it stops (`trap_wipe_slot`).
- A release whose size is not known stops instead of wiping a guess.

Wiping is part of every build. It is not an option.

## Allocators of the program

A program with its own allocator (a pool carved out of one `malloc`ed block) can tell TzD about its parts:

- `__tzd_narrow(p, n)`: give the part its own bounds when it is handed out.
- `__tzd_wipe(p, n)`: overwrite the part and drop its records when it is given back.

Without these the whole pool is one object to TzD. The Apache 1.3 build states its pool parts this way through a patch.

## Gaps

- The "written" bit is per 16 bytes: an unset field that shares 16 bytes with a written one is not seen.
- A pointer to an ended local that is kept only in a register, or in a local whose address is never taken, is not marked.
- Use after free inside a program's own pool is not seen unless the allocator states its parts.
