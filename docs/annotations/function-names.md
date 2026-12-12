# Annotation: group names of functions

[TzD documentation](../README.md) › [Annotations](README.md) › Group names of functions

```c
// @tzd group=G1,G2
static void function(...) { ... }
```

## Contents

- [Purpose](#purpose)
- [Form](#form)
- [What a name is](#what-a-name-is)
- [Example: a group name for several functions](#example-a-group-name-for-several-functions)
- [A function given the group's own name](#a-function-given-the-groups-own-name)
- [Written away from the function](#written-away-from-the-function)
- [Variation: aliases](#variation-aliases)
- [Variation: functions of a header](#variation-functions-of-a-header)
- [Variation: library functions](#variation-library-functions)
- [Uniqueness](#uniqueness)
- [Constraints](#constraints)
- [Errors](#errors)

## Purpose

A `writer=` or `onetime=` list holds names. A function's identifier is one name it has. This annotation gives a function more names, so that:

- several functions can be listed under one name (`cache-io` instead of six identifiers),
- two functions that share an identifier (two `static void load(void)` in different files) can each be listed, under names that tell them apart,
- a list need not change when a function is renamed or split.

## Form

```
// @tzd group=G1[,G2,...]
```

directly before a function **definition**. The only key is `group`: the names given to the function.

The key `group=` means the same in both places: what follows it belongs to the groups named. Before a variable it names the group the variable is in (one name, `G`). Before a function it names the groups the function is in (`G1,G2`), and those are the names a `writer=` or `onetime=` list holds.

## What a name is

- A name is letters, digits, `_` and `-`. `writer-01` is a name.
- A list entry `G1` means: every function that was given the name `G1`, and the function whose own identifier is `G1`, if there is exactly one such function in the program and `G1` is not also a given name.
- Names are managed as ids. At run time a function carries the set of ids it was given; a check asks whether one of them is in the group's list. The text of a name is never compared at run time.

## Example: a group name for several functions

```c
// @tzd group=filecache writer=cache-io
static struct page cached;

// @tzd group=cache-io
static void fill(struct page *p) { /* ... */ }

// @tzd group=cache-io
static void update(struct page *p) { /* ... */ }

static void scan(struct page *p) { /* not named: a store stops */ }
```

`fill` and `update` are writers of `filecache`. Adding a third writer is one comment at that function; the variable's annotation does not change.

A function can be given several names, in one annotation (`group=cache-io,journal`) or in several.

Tests: `ok_name_group_on_function`, `trap_name_other_function`.

## A function given the group's own name

A function given the name of a data group is a writer of that group. No `writer=` list is needed:

```c
struct rec { char tag[4]; char rest[12]; };

// @tzd member=rec.tag group=rec-tail reach=end

// @tzd group=rec-tail
static void fill(struct rec *r)
{
    char *p = r->tag;
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}
```

`rec-tail` is the group of the member and a name of `fill`. Test: `ok_name_group_direct`.

A group whose name was given to no function and that has no list has no holders (`trap_reach_no_holder`).

## Written away from the function

```c
// @tzd function=F group=G1[,G2,...]
```

For sources that are compiled as they are. It stands anywhere before `F` is defined, typically in a header given with `-include`, and gives the names to function `F` of the unit.

```c
// @tzd function=fill group=writer-01
// @tzd member=rec.tag group=g writer=writer-01 reach=end

#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

static void fill(struct rec *r)         /* the source has no annotation */
{
    char *p = r->tag;
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}
```

Rules:

- `F` is an identifier (letters, digits, `_`).
- Several `function=F` lines for one `F` add up.
- A unit that does not define `F` is not affected. The line can therefore be in a header shared by all units; it names the `F` of each unit that has one. To name only one of two same-named functions, give the line only to that unit.

Test: `ok_name_function_elsewhere`.

## Variation: aliases

An alias of a function is one more name of that function:

```c
// @tzd group=cfg writer=set_mode
static int mode;

void set_mode_impl(int m);
extern __typeof(set_mode_impl) set_mode __attribute__((alias("set_mode_impl")));

void set_mode_impl(int m) { mode = m; }
```

The list names `set_mode`; the function is `set_mode_impl`. This is how library functions with internal and public names (`__memcpy` and `memcpy`) are named by their public name.

Constraint: the names of a function are fixed when its body starts. An alias that a list names must be declared **before** the function is defined. Declared after, it is a compile error that says to write `// @tzd group=NAME` before the function instead (`err_name_alias_after`).

Tests: `ok_name_alias`.

## Variation: functions of a header

A `static inline` function defined in a header is compiled in every unit that includes it. It is **one function**: one definition, at one place (file and line), however many units contain a copy and however each unit spells the header's path in its `#include`. A list may name it by its identifier.

Two different functions with the same identifier in two files are two functions, and the identifier names neither.

A header function that a unit never uses has no code and no name in that unit.

## Variation: library functions

Functions of the C library are named like any other:

- libd is built with `-ftzd-export-names`: every public function is named by its own identifier, so a list may say `onetime=memcpy,strlen`.
- The functions that work underneath a public libd function carry the public function's name as a group name. `onetime=strcat` therefore lets the `strcpy` and `strlen` that `strcat` is built from work as well, without listing them.
- In the default mode the checked functions of libc2d carry both names; a stop message shows them: `by tzd_strcpy [its names: tzd_strcpy,strcpy]`.

A library function is never a writer on its own and never acts for its caller implicitly. See [Permission for one call](onetime.md#library-functions).

## Uniqueness

A listed name must mean what the author of the list thinks it means. Therefore:

1. A listed name that is the **own identifier of two functions** is an error.
2. A name that is a **group name given to functions and also the own identifier of a function that was not given it** is an error: the list would name that function too.

```c
// @tzd member=rec.tag group=g writer=fillers reach=end

// @tzd group=fillers
static char *open_tag(struct rec *r) { return r->tag; }

static void fillers(char *p) { /* ... */ }      /* error: also named "fillers" */
```

These are checked three times: at compile time inside a unit, at link time across units (`bin/tzd` removes the program), and at start-up by the runtime.

```
tzd: the name load in a writer= or onetime= list is not unique: it is the name of more than one function, or a group name and the name of a function that was not given it.  Give the functions their own group names (// @tzd group=NAME on the function) and list those
```

The fix is always the same: give the functions their own group names and list those. Never work around it by relying on which file a function is in.

Tests: `err_name_group_and_function`; link: `tests/run_groups_link.sh`.

## Constraints

- The annotation stands before a definition, not before a prototype.
- A function that is not named in any list and was given no name holds no group. It can still call, be called, and read.
- Names given to a function are part of its compiled code. Changing them means recompiling the unit that defines the function.
- The number of functions with given names in one unit is limited (4096).

## Errors

| Message | Cause |
|---|---|
| `a @tzd annotation on a function is group=G1,G2: the group names of the function` | another key before a function |
| `a @tzd function= annotation is function=F group=G1,G2` | malformed |
| `G1: group names (letters, digits, _, -) separated by ,` | a bad name |
| `G1 is in a writer= or onetime= list and is an alias of function F, which is already defined: write // @tzd group=G1 before that function` | an alias declared after the definition |
| `too many functions with group names in one unit` | |
| `the name G1 ... is not unique` | see [Uniqueness](#uniqueness) |
