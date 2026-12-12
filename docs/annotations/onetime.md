# Annotation: permission for one call

[TzD documentation](../README.md) › [Annotations](README.md) › Permission for one call

```c
// @tzd group=G writer=G1 onetime=G3,G4
```

## Contents

- [Purpose](#purpose)
- [Form](#form)
- [The rule](#the-rule)
- [Example](#example)
- [Variation: each level is listed](#variation-each-level-is-listed)
- [Variation: an unnamed function in between](#variation-an-unnamed-function-in-between)
- [Variation: called by someone else](#variation-called-by-someone-else)
- [Variation: callbacks](#variation-callbacks)
- [Library functions](#library-functions)
- [Variation: onetime for a member reach](#variation-onetime-for-a-member-reach)
- [writer or onetime](#writer-or-onetime)
- [How the caller is known](#how-the-caller-is-known)
- [Constraints](#constraints)
- [Errors and stops](#errors-and-stops)

## Purpose

General functions (`memcpy`, `strlen`, a formatting function, a function that frees) are not the rightful writers of anything. But a writer calls them to do its work. If they were listed as writers, every caller of `memcpy` in the program could write the group's memory through it, and the group would stop nothing.

`onetime=` gives such a function the group **only for the call a holder makes**, and takes it away when the call returns.

## Form

`onetime=G3,G4,...` is a key of a group's annotation, next to `writer=`:

```
// @tzd group=G writer=G1,... onetime=G3,...                     (before a variable)
// @tzd group=G writer=G1,... onetime=G3,... reach=LIMIT         (before a member)
// @tzd variable=NAME group=G writer=... onetime=...             (by name)
// @tzd member=TYPE.FIELD group=G writer=... onetime=... reach=LIMIT  (by name)
// @tzd memory=NAME group=G writer=... onetime=...               (kernel mode)
```

The values are [names](README.md#names), like the values of `writer=`. Like the writer list, a group has one `onetime=` list in the whole program.

## The rule

A function named in `onetime=` holds the group **while it runs in a call made by a function that holds the group**: a writer, or another `onetime` function that is itself in such a call.

- The permission is for **that call** and for **that function**.
- A function it calls needs its own entry. Each further level of the call chain is listed.
- A function that is not named, standing in between, ends the chain.
- When the call returns, nothing is left. The function cannot keep the permission for later, and a call from anywhere else does not have it.
- A pointer is not a permission. Having received a pointer to the group's memory once does not help.

## Example

```c
#include <stdlib.h>
#include <string.h>

struct rec { char tag[4]; char rest[12]; };

// @tzd member=rec.tag group=g writer=fill onetime=memset reach=end

static void fill(struct rec *r)
{
    memset(r->tag, 'a', 16);        /* memset works for fill: allowed */
}

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return r->rest[11] == 'a' ? 0 : 1;
}
```

Without `onetime=memset` the same program stops inside `memset`: it is a function like any other, and the group does not name it (`trap_onetime_library_not_listed`).

Test: `ok_onetime_library`.

## Variation: each level is listed

The permission reaches the function named and no further. What that function calls must be listed too:

```c
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end

static void deeper(char *p, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = 'a';                 /* stops: deeper is not named */
}
static void put(char *p, int n) { deeper(p, n); }
static void fill(struct rec *r) { put(r->tag, 16); }
```

```
tzd: access past a member with a declared reach by deeper, which is not named by group g (g: writer=fill onetime=put)
```

With `onetime=put,deeper` it runs. Every level that touches the memory is written down; the list is the complete statement of who works on the group's memory and for whom. This is deliberate: a permission that spread to everything a listed function calls could not be audited.

Tests: `trap_onetime_depth`, `ok_onetime_depth_listed`.

## Variation: an unnamed function in between

```c
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end

static void put(char *p, int n) { /* writes p[0..n) */ }
static void plain(char *p) { put(p, 16); }      /* not named */
static void fill(struct rec *r) { plain(r->tag); }
```

`put` is listed, but it was called by `plain`, which does not hold the group. `put` stops. Either `plain` is listed too, or `fill` calls `put` itself.

Test: `trap_onetime_through_plain`.

## Variation: called by someone else

```c
static char *kept;

static void fill(struct rec *r) { kept = r->tag; put(r->tag, 16); }   /* allowed */
static void other(void)         { put(kept, 16); }                    /* stops */
```

The same function, the same pointer, the same memory. The second call is made by `other`, which holds nothing, so `put` has no permission in it.

Test: `trap_onetime_other_caller`.

## Variation: callbacks

A library function that calls back into the program is one level; the callback is the next:

```c
// @tzd member=rec.keys group=g writer=sort_them onetime=qsort,cmp reach=end

static int cmp(const void *a, const void *b)
{
    return *(const int *) a - *(const int *) b;
}
static void sort_them(struct rec *r) { qsort(r->keys, 8, sizeof(int), cmp); }
```

`sort_them` holds the group, calls `qsort` (listed), which calls `cmp` (listed).

Who called is recorded **per call**, not in one shared place. So when a callback returns, the function that called it is again working for *its* caller:

- `qsort` called by a function that does not hold the group has no permission, also after it called a comparison function that is itself a writer (`trap_onetime_callback_caller`).

Test: `ok_onetime_callback`.

## Library functions

No library function acts for its caller on its own. `memcpy`, `strlen` and `printf` pass only when the group lists them.

- With libd, public functions are named by their identifiers, and the functions underneath a public function carry its name: `onetime=strcat` covers the `strcpy` and `strlen` inside `strcat`. This is the one place where a listed name covers more than one level, and it covers only the library's own internals of that public function.
- The stop message names the function that was refused, the chain of calls it came by, its names, and the group's lists. A missing entry is read from the message.

```
tzd: write to memory of group filecache by tzd_strcpy [its names: tzd_strcpy,strcpy], which is not named by group filecache (filecache: writer=cache_fill)
```

Here `cache_fill` is a writer and calls `strcpy`; the fix is `onetime=strcpy`.

## Variation: onetime for a member reach

`onetime=` works the same for a [member reach](member-reach.md): a `onetime` function may go past the member, up to the limit, while it works for a holder. Most examples on this page are of that kind, because clearing or copying "from this member to the end" is usually done with `memset` or `memcpy`.

## writer or onetime

| Put a function in | When |
|---|---|
| `writer=` | it is a rightful writer of this memory: it belongs to the module that owns the data, and may write it whenever it runs |
| `onetime=` | it is a general tool that works on whatever it is handed: string and memory functions, formatting, allocation and release, sorting, a helper shared with unrelated code |

A function in `writer=` can be called by anyone and still write. A function in `onetime=` can write only when a holder calls it. When in doubt, `onetime=` is the narrower choice.

## How the caller is known

- A function that some group names tells the runtime, right before each call it makes, that the call is made by it.
- The called function takes this at its entry. The position on the stack is compared as well, so a function entered some other way (a signal handler, a jump) cannot take a permission that was meant for a call.
- The record is per call and per thread. It is not one variable that the latest call overwrites.
- Functions that no group names do none of this.

## Constraints

- `onetime=` needs `group=`, and a `writer=` list or functions given the group's name: with no holder nobody can ever make the call.
- A `onetime=` function that no holder ever calls is reported by `bin/tzd-flow`: the permission cannot get to it, so the callers on the way are missing from the list.
- Calls through a function pointer are calls: the callee must be named like any other.
- Not available with `-ftzd-mpx`.
- In kernel mode the rule is the same; the kernel's allocator functions, `memcpy` and `memset` are listed level by level ([Kernel mode](../reference/kernel-mode.md#permission-for-one-call-in-the-kernel)).

## Errors and stops

| Message | Cause |
|---|---|
| `writer= and onetime= need group=` | lists without a group |
| `group G was declared with writer=... onetime=...` | a second, different `onetime=` list for the group |
| (run time) `write to memory of group G by F ..., which is not named by group G` | F is not listed, or is `onetime` and was not called by a holder |
| (run time) `access past a member with a declared reach by F, which is not named by group G` | the same, for a reach |
| (link) `tzd-flow: ... is not named by the group` | the search found a function on the way that the list lacks |
