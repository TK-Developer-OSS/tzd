# Annotation: write group

[TzD documentation](../README.md) › [Annotations](README.md) › Write group

```c
// @tzd group=G writer=G1,G2
static T variable;
```

## Contents

- [Purpose](#purpose)
- [Form](#form)
- [What is enforced](#what-is-enforced)
- [Example](#example)
- [Variation: several variables in one group](#variation-several-variables-in-one-group)
- [Variation: a group without a list](#variation-a-group-without-a-list)
- [Variation: with onetime](#variation-with-onetime)
- [Variation: a struct member in the group](#variation-a-struct-member-in-the-group)
- [Written away from the variable](#written-away-from-the-variable)
- [Variation: the same group in several units](#variation-the-same-group-in-several-units)
- [What is not restricted](#what-is-not-restricted)
- [Constraints](#constraints)
- [Errors](#errors)
- [Finding the writers](#finding-the-writers)

## Purpose

Some vulnerabilities write memory that is in bounds, live and initialized, from code that is not its rightful writer: a shared cache handed out by reference and changed in place by a function that was only meant to read it. Bounds and lifetime checks do not see this, because the pointer is valid.

A write group states who may write a piece of memory. Everyone else is stopped at the store.

## Form

```
// @tzd group=G [writer=G1,G2,...] [onetime=G3,G4,...]
```

directly before the definition of a variable with static storage (a global or a `static` variable).

| Key | Value |
|---|---|
| `group` | the name of the group the variable belongs to (one name) |
| `writer` | group names: the functions of these groups may write the group's memory, at any time |
| `onetime` | group names: the functions of these groups may write it only while working for a holder ([Permission for one call](onetime.md)) |

Names: see [common rules](README.md#names).

## What is enforced

For a variable `v` of group `G`:

1. **A store through a pointer** into `v` by a function that does not hold `G` stops the program at the store. This holds for any pointer to any part of `v`, however it got to the function: as an argument, through a struct, from a global, handed out long before.
2. **A store that names `v`** (`v = ...`, `v.f = ...`, `v[i] = ...`) in a function that does not hold `G` is a **compile error**.
3. **Library functions are functions.** `memcpy(&v, ...)` or `strcpy(v, ...)` called by a writer stops inside the library function unless that function is listed in `onetime=`.
4. A store into the region that holds grouped variables at an address that belongs to none of them stops as well.

The bounds check comes first and is unchanged: a holder that writes past `v` stops like anyone else.

## Example

```c
#include <string.h>

// @tzd group=filecache writer=cache_fill onetime=strcpy
static char cache[32];

static void cache_fill(const char *s)
{
    strcpy(cache, s);               /* a writer, and strcpy works for it */
}

static void to_upper(char *p)       /* not a writer */
{
    for (; *p; p++)
        if (*p >= 'a' && *p <= 'z')
            *p = (char) (*p - 'a' + 'A');
}

int main(void)
{
    cache_fill("hello");
    to_upper(cache);                /* stops at the first store */
    return 0;
}
```

```
tzd: write to memory of group filecache by to_upper, which is not named by group filecache (filecache: writer=cache_fill onetime=strcpy)
```

`to_upper` has a valid pointer to live memory and stays in bounds. It is stopped because the group does not name it.

Tests: `ok_group_writer`, `trap_group_write`, `trap_group_memcpy`, `err_group_direct_write`.

## Variation: several variables in one group

The first annotation declares the lists. Later annotations of the group leave them out and share them:

```c
// @tzd group=cfg writer=load
static int a;

// @tzd group=cfg
static int b;

static void load(void) { a = 1; b = 1; }        /* allowed: both */
int main(void) { load(); b = 2; return a + b; } /* error: main writes b */
```

Repeating the same lists is allowed. Giving different lists is a compile error (`err_group_writers_differ`, `err_group_shared_not_writer`).

## Variation: a group without a list

```c
// @tzd group=frozen
static const char *banner = "v1";
```

A group with no `writer=` list has no writers, unless its name is given to functions ([Group names of functions](function-names.md#a-function-given-the-groups-own-name)). The variable keeps its initial value for the life of the program; any store stops (`write to memory of group frozen by set, which is not named by group frozen (frozen:)`).

## Variation: with onetime

```c
// @tzd group=counter writer=bump onetime=add
static int count[2];

static void add(int *p, int n) { *p += n; count[1] += n; }
static void bump(void) { add(&count[0], 2); }
```

`add` writes the group's memory through a pointer and by name, but only in a call made by `bump`. Called from anywhere else it stops. See [Permission for one call](onetime.md). Tests: `ok_group_onetime_store`, `trap_group_onetime_store`.

## Variation: a struct member in the group

A member's annotation and a variable's annotation may name the same group. They share the lists:

```c
// @tzd group=cfg writer=load onetime=memset
static int cfg_gen;

struct rec {
    int n;
    // @tzd group=cfg reach=end
    int head[2];
    int tail[2];
};

// @tzd group=cfg
static struct rec cfg;
```

The member annotation gives `head` a [reach](member-reach.md) that only holders of `cfg` may use; the variable annotations put `cfg_gen` and `cfg` under the group's writers. Test: `ok_group_var_member_shared`.

## Written away from the variable

```c
// @tzd variable=NAME group=G [writer=...] [onetime=...]
```

For sources that are compiled as they are. The annotation stands anywhere before the definition (usually in a header given with `-include`) and applies to the definition at file scope of a variable named `NAME` in the unit. Keys and meaning are those of the in-place form.

```c
// @tzd variable=level group=config writer=load_config
static int level;                   /* the source itself has no annotation */

static void load_config(void) { level = 2; }
static void bump(int *p) { *p += 1; }

int main(void)
{
    load_config();
    bump(&level);                   /* stops */
    return 0;
}
```

Rules:

- One variable, one group. A second `variable=NAME` with another group is a compile error (`err_group_variable_two_groups`). A second one with the same group is allowed.
- `NAME` is an identifier (letters, digits, `_`).
- A unit that does not define `NAME` is not affected.
- In kernel mode this is how global variables get their group: all lines are in one header ([Kernel mode](../reference/kernel-mode.md#write-groups-in-the-kernel)).

Tests: `ok_group_variable_remote`, `trap_group_variable_remote`, `err_group_variable_remote`.

## Variation: the same group in several units

A group may have variables in several translation units. Each unit that annotates it gives the same lists or none.

- At link time `bin/tzd` compares the lists of all units. On a mismatch it prints the two lists and removes the program:

  ```
  tzd: group cfg has different lists in different translation units: ...
  ```

- At start-up the runtime repeats the comparison, so a program linked around the driver stops before `main`.

In practice the lists are written once, in a header every unit includes.

## What is not restricted

- **Reading.** Any function may read the variable, directly or through a pointer. There is no read group.
- **Taking the address and passing it on.** Pointers to grouped memory are passed, stored and returned as in plain C.
- **Memory without a group.** A program with no annotations behaves exactly as before.
- **What a writer writes.** A holder may write any value to any part of the group's memory.

## Constraints

- The variable has static storage. Groups on automatic variables and on heap objects of user programs are not implemented.
- The annotation covers the first variable its declaration declares. Declare one variable per annotated declaration: in `static int a, b;` only `a` is in the group.
- A unit compiled with `-ftzd-delegate-unit` (library code that writes with its caller's permission) cannot declare a group.
- The number of groups in one unit is limited by a table of the compiler.
- A writer named in a list must exist as a function somewhere in the program for the name to mean anything; a name that no function has names nobody.

## Errors

| Message | Cause |
|---|---|
| `F writes V of group G, but the group does not name it` | a store that names the variable in a function that does not hold the group |
| `group G was declared with writer=... onetime=...` | a second, different list in the unit |
| `variable V belongs to group G: one variable, one group` | two `variable=` lines with different groups |
| `a @tzd variable= annotation is variable=NAME group=G writer=G1,G2 onetime=G3` | malformed |
| `writer= and onetime= need group=` | lists without `group=` |

Run-time stops: [Stops of write groups and reach](../reference/stops.md#stops-of-write-groups-and-reach).

## Finding the writers

A missing writer stops the program only on the path that goes there. To find the functions before the program runs, the lists are checked against the whole program:

- A direct store is found by the compiler (rule 2 above).
- In kernel mode `bin/tzd-flow` follows every pointer to the group's memory and lists the functions that store through it and are not named ([Driver: the search tool](../reference/driver.md#the-search-tool-bintzd-flow)).
- The stop message itself names the function, its names and the group's lists, so the missing entry can be read from it.
