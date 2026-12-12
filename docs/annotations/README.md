# Annotations: common rules

[TzD documentation](../README.md) › Annotations

## Contents

- [What an annotation is](#what-an-annotation-is)
- [The patterns](#the-patterns)
- [Syntax](#syntax)
- [Placement](#placement)
- [Annotations that name their target](#annotations-that-name-their-target)
- [Names](#names)
- [One group, one list](#one-group-one-list)
- [Who holds a group](#who-holds-a-group)
- [When the rules are checked](#when-the-rules-are-checked)
- [Errors every annotation shares](#errors-every-annotation-shares)
- [Not implemented](#not-implemented)

## What an annotation is

An annotation is a comment that begins with `@tzd`:

```c
// @tzd group=filecache writer=cache_fill onetime=memcpy
static struct page cached;
```

C source does not record who may write a piece of memory, or that a function goes past a struct member on purpose. The compiler cannot guess either. An annotation states it, and the compiler and the runtime enforce it.

Because an annotation is a comment, every other compiler sees plain C. The same source builds with GCC and with TzD.

Annotations **add** checks, with one exception: `reach=` lets named functions go past a member, up to a stated limit ([Member reach](member-reach.md)).

## The patterns

| Pattern | Form | Page |
|---|---|---|
| Write group | `// @tzd group=G writer=G1,G2` before a variable | [group-writer.md](group-writer.md) |
| Group names of functions | `// @tzd group=G1,G2` before a function | [function-names.md](function-names.md) |
| Permission for one call | `onetime=G3,G4` in a group's annotation | [onetime.md](onetime.md) |
| Member reach | `// @tzd group=G reach=LIMIT` before a struct member | [member-reach.md](member-reach.md) |
| Kernel memory | `// @tzd memory=NAME group=G` (kernel mode) | [kernel-memory.md](kernel-memory.md) |
| Stated stop of the search | `// @tzd kept=TYPE.FIELD group=G` (kernel mode) | [kept.md](kept.md) |
| The unit of the lists | `// @tzd unit=groups` (kernel mode) | [unit-groups.md](unit-groups.md) |

## Syntax

```
// @tzd key=value key=value ...
/* @tzd key=value key=value ... */
```

- A line comment or a block comment. `@tzd` is the first word in it, followed by white space.
- The rest is `key=value` words separated by white space.
- A key is letters, digits and `_`. A value runs to the next white space: **no spaces inside a value**, also not after the commas of a list.
- A key appears once in an annotation.

```c
// @tzd group=cfg writer=load,save        correct
// @tzd group=cfg writer=load, save       error: "save" is taken for a key
// @tzd group = cfg                       error: malformed
// @tzd                                   error: empty
```

A comment that does not start with `@tzd` is an ordinary comment, also when the word appears later in it (`ok_annot_plain_comments`).

## Placement

An annotation applies to the declaration that follows it **directly**. Between the end of the comment and the next token of the program there may be only white space: no preprocessor directive, no other text.

```c
// @tzd group=g writer=f
static int v;              /* applies to v */
```

```c
// @tzd group=g writer=f
#define N 4                /* a directive in between */
static int v[N];           /* error: the annotation applies to nothing */
```

Rules:

- Several annotations may stand before one declaration, each in its own comment.
- An annotation covers the first variable its declaration declares. Declare one variable per annotated declaration: in `static int a, b;` only `a` is in the group.
- An annotation inside a preprocessor directive (for example in a macro body) is an error.
- An annotation that no declaration took is an error at the end of the unit. Nothing is silently ignored.

What an annotation may stand before:

| Before | Allowed keys |
|---|---|
| a variable definition | `group`, `writer`, `onetime` |
| a struct or union member | `group`, `writer`, `onetime`, `reach` |
| a function definition | `group` (the names given to the function) |

## Annotations that name their target

Software that is compiled as it is cannot have comments added to its source. For it, each pattern has a form that names its target and stands anywhere before the target is used, typically in a header given to every unit with `-include`:

| Form | Stands for |
|---|---|
| `// @tzd variable=NAME group=G ...` | the annotation before variable `NAME` |
| `// @tzd member=TYPE.FIELD group=G ... reach=LIMIT` | the annotation before member `FIELD` of `TYPE` |
| `// @tzd function=F group=G1,G2` | the annotation before function `F` |
| `// @tzd memory=...`, `// @tzd kept=...`, `// @tzd unit=groups` | kernel mode; they have no in-place form |

These apply where they stand, to no following declaration, so the placement rule does not apply to them. Their meaning is that of the in-place form.

## Names

What `group=`, `writer=` and `onetime=` hold are **names**: group names, all of one kind, in one name space.

The letters these pages use, the same on every page and in the compiler's messages:

| Letter | Stands for |
|---|---|
| `G`, `G1`, `G2`, ... | a group name, wherever it stands. `G` alone is the group the data belongs to (`group=G` before a variable or a member, or with `variable=`, `member=`, `memory=`, `kept=`); `G1`, `G2` are the groups of functions in a `writer=` list; `G3`, `G4` those in a `onetime=` list. `group=G1,G2` before a function puts the function in those groups |
| `F` | the identifier of a function (`function=F`) |
| `NAME` | the identifier of a variable (`variable=NAME`), or what the runtime knows a memory as (`memory=NAME`) |
| `TYPE`, `FIELD`, `FIRST..LAST` | a struct type and its members (`member=TYPE.FIELD`, `kept=TYPE.FIELD`, `reach=through:FIELD`, `fields=TYPE.FIRST..LAST`) |
| `CACHE` | the name of a slab cache (`memory=slab:CACHE`) |
| `LIMIT` | the limit of a reach (`reach=LIMIT`) |

Every one of them is a group name of the same kind; the digit only tells them apart in one line. A function given the name `G` of a data group is a writer of that group.

- A name is letters, digits, `_` and `-`.
- A name is unique in the whole program.
- A function has its own name (its identifier). It can be given further names ([Group names of functions](function-names.md)); a list then names every function that was given the name.
- A list never holds a file name or a path. Two functions with the same identifier cannot both be meant by one name: they are given distinct group names.
- At run time nothing compares the text of a name. A name is an id; the text is used only in messages.

A function's own name works in a list only because, and as long as, it is unique in the program.

## One group, one list

A group has one `writer=` list and one `onetime=` list in the whole program.

- The first annotation of a group that gives lists declares them.
- A later annotation of the same group gives **the same lists** or **leaves them out** and shares them, wherever it stands in the unit.
- A different list inside a unit is a compile error. Across units the lists are compared when the program is linked (the output is removed on a mismatch) and again when it starts.
- A group with no list, whose name was given to no function, has no holders: nobody may write its memory or use its reach.

```c
// @tzd group=cfg writer=load onetime=memset
static int cfg_gen;

// @tzd group=cfg                       /* shares writer=load onetime=memset */
static struct rec cfg;

// @tzd group=cfg writer=load,save      /* error: the group was declared with writer=load */
static int other;
```

## Who holds a group

A function **holds** group G when:

1. it is named in G's `writer=` list (by its own name or by a group name it was given), or it was given the name G itself; or
2. it is named in G's `onetime=` list **and** is running in a call made by a function that holds G.

Holding is the only thing the run-time checks ask. A pointer is not a permission: handing a pointer to grouped memory to a function does not let that function write it.

No function acts for its caller on its own. `memcpy` called by a writer is not a writer; it is listed in `onetime=` if the writer uses it on the group's memory.

## When the rules are checked

| When | What |
|---|---|
| compile time | the syntax and placement of annotations; lists that differ inside a unit; a store that names a grouped variable in a function that does not hold the group; a reach that runs past its struct |
| link time (`bin/tzd`) | one list per group across units; names unique in the program; the search for functions that are not named (`bin/tzd-flow`) |
| start-up | the link-time checks again, in the runtime |
| run time | every store into grouped memory; every access past a member with a reach |

The run-time check is the one that decides. The earlier ones find mistakes sooner.

## Errors every annotation shares

| Message | Cause |
|---|---|
| `malformed @tzd annotation: write key=value words` | a word without `=`, an empty value, a stray character |
| `empty @tzd annotation` | `// @tzd` and nothing else |
| `too many keys in one @tzd annotation` | |
| `@tzd annotation inside a preprocessor directive` | the comment is on a `#` line or its continuation |
| `a @tzd annotation applies to a variable definition or a function here` | the next declaration is something else, or something stands in between |
| `unknown or repeated key K in a @tzd annotation on a variable` | a key the target does not take, or a key twice |
| `writer= and onetime= need group=` | lists without a group |
| `group name G: letters, digits, _ and -` | a name with other characters |
| `group G was declared with writer=... onetime=...: a later annotation of the group gives the same lists or leaves them out` | two different lists for one group in a unit |
| `too many groups in one unit` | a fixed table of the compiler is full |

Tests: `err_annot_gap`, `err_annot_nothing`, `err_annot_unknown_key`, `err_annot_member_key`, `err_group_writers_differ`.

## Not implemented

- **Typed void pointers** (`// @tzd type=array,struct_a` on a `void *` declaration: the role of each pointer level) are designed and not implemented.
- **Groups on heap objects in user programs** are not implemented. In kernel mode slab objects and pages can belong to a group ([Kernel memory](kernel-memory.md)).
- **`onetime=` with `-ftzd-mpx`** is not available.
