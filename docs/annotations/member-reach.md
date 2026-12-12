# Annotation: member reach

[TzD documentation](../README.md) › [Annotations](README.md) › Member reach

```c
struct ctx {
    // @tzd group=G writer=N1,N2 reach=LIMIT
    T member;
    ...
};
```

## Contents

- [Purpose](#purpose)
- [Form](#form)
- [The rule](#the-rule)
- [Example](#example)
- [The limits](#the-limits)
- [Variation: reach=end](#variation-reachend)
- [Variation: reach=through:MEMBER](#variation-reachthroughmember)
- [Variation: reach=bytes:N](#variation-reachbytesn)
- [Variation: reach=alloc](#variation-reachalloc)
- [Going back to the enclosing object](#going-back-to-the-enclosing-object)
- [Written away from the member](#written-away-from-the-member)
- [Variation: members of unnamed types](#variation-members-of-unnamed-types)
- [Variation: nested members](#variation-nested-members)
- [The ledger and its limit](#the-ledger-and-its-limit)
- [What a reach is not](#what-a-reach-is-not)
- [Constraints](#constraints)
- [Errors and stops](#errors-and-stops)
- [Finding the functions before the program runs](#finding-the-functions-before-the-program-runs)

## Purpose

In TzD the address of a struct member has the member's bounds ([Pointers and bounds](../reference/pointers.md#the-address-of-a-member)). Existing C code sometimes goes past a member on purpose:

- clearing or copying "from this member to the end of the struct",
- C-style inheritance: the base struct is the first member, and code casts `&d->base` back to the derived type,
- a header member followed by a body,
- a tail array declared `[1]` and allocated larger.

TzD treats this as a compromise that must be stated: the member's annotation names **how far** the address may reach, and **which functions** may use that.

This is the one annotation that allows more than the default instead of less.

## Form

```
// @tzd group=G [writer=N1,...] [onetime=M1,...] reach=LIMIT
```

directly before a member of a struct or union.

| Key | Value |
|---|---|
| `group` | the group whose holders may use the reach (required) |
| `writer`, `onetime` | the group's lists; left out when another annotation of the group gives them |
| `reach` | the limit: `end`, `through:MEMBER`, `bytes:N` or `alloc` |

## The rule

1. The pointer formed from the member's address **always has the member's own bounds**. The reach belongs to the member, not to the pointer.
2. When a function that holds the group forms the address, the runtime notes in a ledger that this member of this object is *open*: how far, and for which group.
3. An access past the member is let through only when
   - the member is open,
   - the access is within the limit, and
   - **the function doing the access holds the group** (a writer, or a `onetime` function in a call from a holder).
4. Everyone else gets the ordinary out-of-bounds stop at the end of the member.

So the reach is checked at the access, against the function that makes it. Handing the pointer to another function does not hand over the reach.

Where the address is formed in a holder, the compiler prints a warning that marks the compromise:

```
t.c:8:57: warning: tzd: compromise: the address of member 'base' reaches past the member by annotation (a fixed extent in its struct)
```

## Example

```c
#include <stdlib.h>

struct base { int id; };
struct derived {
    // @tzd group=g writer=open_it reach=end
    struct base base;
    int extra;
};

static struct base *open_it(struct derived *d) { return &d->base; }
static struct base *other(struct derived *d)   { return &d->base; }

int main(void)
{
    struct derived *d = malloc(sizeof *d);
    ((struct derived *) open_it(d))->extra = 1;     /* stops: main is not a holder */
    return 0;
}
```

`main` is not named by the group, so its access past `base` stops although `open_it` formed the address:

```
t.c:15: tzd: out-of-bounds pointer access
tzd: access past a member with a declared reach by main, which is not named by group g (g: writer=open_it)
```

With `writer=open_it,main` the access is allowed. The address formed in `other` never opens the member, whoever uses it.

Tests: `ok_base_member_named`, `trap_reach_not_writer`, `trap_reach_receiver_not_writer`.

## The limits

| `reach=` | The address may reach | Typical use |
|---|---|---|
| `end` | to the end of the one struct or union the member is in | base struct first; clear to the end |
| `through:MEMBER` | to the end of a later member `MEMBER` of the same struct | a run of adjacent members used as one buffer |
| `bytes:N` | N bytes from the start of the member | a fixed, known overlap |
| `alloc` | to the end of the memory the struct was reached with | tail arrays allocated larger than declared |

`end`, `through:` and `bytes:` are fixed extents inside one struct object, known at compile time. `alloc` depends on the allocation and is found at run time.

## Variation: reach=end

```c
struct req {
    // @tzd group=g writer=main reach=end
    struct hdr n;
    char buf[32];
};
```

`&req.n` may reach to the end of `req` in holders of `g`. For a union member, `end` is the end of the union: a small member's address may reach the bytes of a larger one.

```c
union {
    // @tzd group=g writer=main reach=end
    struct sa4 sa;          /* 16 bytes */
    struct sa6 sin6;        /* 28 bytes */
} u;
```

Past the end of the struct it stops, also for a holder (`trap_annot_whole_member_end`).

## Variation: reach=through:MEMBER

```c
struct ctx {
    int wbuf[4];
    // @tzd group=hashctx writer=ctx_begin,ctx_end onetime=memset reach=through:hash
    long total[2];
    long hash[4];
    int after;
};

static void ctx_begin(struct ctx *c)
{
    memset(c->total, 0, sizeof c->total + sizeof c->hash);   /* allowed */
}
```

The reach ends at the end of `hash`. `after` is not reachable (`trap_reach_through_end`). `MEMBER` must be a later member of the same struct.

## Variation: reach=bytes:N

```c
struct db {
    // @tzd group=g writer=scan reach=bytes:5
    char def[4];
    char off[4];
    int n;
};
```

`def` may be read up to its fifth byte, the first byte of `off` (a string that ends on the next member). N counts from the start of the member. Byte 6 stops (`trap_reach_bytes_end`).

Constraint: a fixed reach cannot run past the end of its struct. `reach=bytes:64` on a member of a 12-byte struct is a compile error (`err_reach_past_struct`).

## Variation: reach=alloc

```c
struct blk {
    int n;
    /* @tzd group=g writer=main reach=alloc */
    char data[1];
};

struct blk *b = malloc(sizeof(struct blk) + 8);
b->data[8] = 3;             /* allowed in a holder: inside the allocation */
```

The reach ends where the memory the struct was reached with ends: the bounds of the pointer `b`. It can never leave the allocation.

For a `[1]` tail array inside nested members, **each level** names its reach to the allocation:

```c
// @tzd member=SAVED_VAR.desired_setting group=g writer=save,restore onetime=memcpy reach=alloc
// @tzd member=uwp.sv group=g reach=alloc
// @tzd member=uwp.sv.v group=g reach=alloc
```

Flexible array members (`data[]`, `data[0]`) need no annotation: they reach to the end of the allocation by their declaration.

Tests: `ok_reach_alloc_nested`, `trap_tail_one_unnamed`.

## Going back to the enclosing object

Code that receives the address of a member and casts it back to the enclosing type goes *back* as well as forward when the member is not at offset 0, or when a header is kept before the object:

```c
// @tzd member=derived.base group=g writer=open_it,close_it reach=end

static struct base *open_it(void)
{
    long *h = malloc(sizeof(long) + sizeof(struct derived));
    struct derived *d = (struct derived *) (h + 1);
    h[0] = 42;
    return &d->base;
}

static long close_it(struct base *b)
{
    struct derived *d = (struct derived *) b;   /* explicit cast, in a holder */
    long *h = (long *) d;
    h--;                                        /* the header before the object */
    long v = h[0];
    free(h);
    return v;
}
```

Rule: an **explicit cast** of the member's address, in a function that holds the group, gives the bounds of the pointer the address was formed from: here the allocation. What the holder then passes on is the object's pointer again, so helpers that receive `d` need not be holders.

Limits:

- The bounds are those of the pointer the address was formed from, not more. If the address was formed from a pointer to an inner object, the cast back gives that inner object (`trap_reach_back_inner_object`).
- After the memory is freed there is nothing to go back to (`trap_reach_back_after_free`).
- A function that does not hold the group gets the member's bounds from the same cast (`trap_reach_back_not_writer`).

Test: `ok_reach_back_cast`.

## Written away from the member

```c
// @tzd member=TYPE.FIELD group=G [writer=...] [onetime=...] reach=LIMIT
```

For sources that are compiled as they are. It stands anywhere before the type is used, usually in a header given with `-include`. `TYPE` is a struct or union tag, or a typedef name. Keys and meaning are those of the in-place form; `group` and `reach` are required.

```c
// @tzd member=ctx.total group=g writer=main onetime=memset reach=through:hash
// @tzd member=db.def group=g reach=bytes:5
```

The second line shares the lists the first one gave to group `g`.

## Variation: members of unnamed types

A member of a struct or union that has no name is named by the way to it:

| Form | Names |
|---|---|
| `member=TYPE.FIELD.FIELD` | a member inside an unnamed struct or union that is itself member `FIELD` of `TYPE` |
| `member=FUNCTION:VARIABLE.FIELD` | a member of a local variable of `FUNCTION` whose type has no name |

```c
// @tzd member=lsa.u.sa group=g writer=main onetime=memset reach=end
// @tzd member=main:req.n group=g reach=end

typedef struct lsa { int len; union { short sa; long sin6[2]; } u; } lsa;

int main(void)
{
    lsa a;
    struct { int n; int ifa; char buf[8]; } req;
    memset(&a.u.sa, 0, sizeof a.u);
    memset(&req.n, 0, sizeof req);
    return 0;
}
```

Constraint: a path goes through unnamed types only. A member of a **named** type is annotated by that type's own name: `member=outer.in.a` where `in` is a `struct inner` is a compile error; write `member=inner.a` (`err_reach_path_named`).

Written in place, an annotation needs no path: it stands before the member, named type or not (`ok_annot_whole_member`).

Test: `ok_reach_path`.

## Variation: nested members

The reach is a property of one member in one struct. When a struct with an open member is itself a member of another struct, the outer member is narrowed by the default rule. To reach further out, the outer level states its own reach, as in the `reach=alloc` example above. Nothing is inherited from the inside.

## The ledger and its limit

The runtime keeps the open members in a ledger: object, member, limit, group.

- An entry is made when a holder forms the address and removed when the memory ends (the block of a local ends, the heap block is freed). A later object at the same address starts with nothing open (`trap_reach_after_scope`).
- The ledger grows as it is used (`ok_reach_many`).
- The number of members open at one time is limited: 163840 by default, set at link time with `bin/tzd --reach-limit=N`. Above it the program stops:

  ```
  tzd: too many members with an open reach at one time
  ```

## What a reach is not

- **Not a wider pointer.** The pointer keeps the member's bounds; functions that do not hold the group are stopped at the member's end as always.
- **Not unlimited.** A holder stops at the limit.
- **Not transferable.** A holder cannot give the reach to a callee by passing the pointer. The callee is named (`writer=` or `onetime=`) or it stops.
- **Not a way around write groups.** If the memory reached is in a write group, that group's check applies as well.
- **Not retroactive.** The address must be formed by a holder. An address formed elsewhere opens nothing.

## Constraints

- `reach=` needs `group=` (`err_reach_no_group`), and the member must have a name.
- One group, one list: two member annotations of one group give the same lists or leave them out (`err_reach_group_writers`).
- A group with a reach but no holder (no list, the name given to no function) opens nothing: the member stays a member (`trap_reach_no_holder`).
- The former `#pragma tzd member_reach` and `whole_member` are errors that point here.
- The number of `member=` annotations in one unit is limited by a table of the compiler.

## Errors and stops

| Message | Cause |
|---|---|
| `a @tzd annotation on a member is group=G writer=N1,N2 onetime=M1 reach=LIMIT` | malformed in-place form |
| `a @tzd member= annotation is member=TYPE.FIELD group=G ... reach=LIMIT; the member may be a path through unnamed types, and the root FUNCTION:VARIABLE` | malformed by-name form |
| `reach= needs a named member` | an unnamed member |
| `@tzd member=T.F: no member M on the way` | a path that does not exist |
| `@tzd member=T.F: X is not of an unnamed struct or union type; name the type of the member itself` | a path through a named type |
| (run time) `access past a member with a declared reach by F, which is not named by group G` | F does not hold the group |
| (run time) `access outside a member with a declared reach` | past the limit |
| (run time) `too many members with an open reach at one time` | the ledger's limit |

## Finding the functions before the program runs

A function that reaches past a member must be named by the member's group, and a missing name stops the program only on the path that goes there. So `bin/tzd` searches the whole program when it links it: it follows the address of every member with a declared reach through arguments, results, struct members, globals and function pointers, and reports every function that can use it past the member and is not named.

```
tzd-flow: group names: put_at (b.c:6) may reach past a member and is not named by the group
```

`bin/tzd-flow --why PROGRAM` prints one way the pointer gets there. Where the search cannot follow the pointer, the link fails until the function is named. See [Driver: the search tool](../reference/driver.md#the-search-tool-bintzd-flow).
