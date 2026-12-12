# Annotation: stated stops of the search

[TzD documentation](../README.md) › [Annotations](README.md) › Stated stops of the search

```c
// @tzd kept=TYPE.MEMBER group=G
```

Kernel mode only (`-ftzd-kernel`). **Provisional**: the form of this annotation is under review and may change.

## Contents

- [Purpose](#purpose)
- [Form](#form)
- [What it does and does not do](#what-it-does-and-does-not-do)
- [Example](#example)
- [Variation: several members for one group](#variation-several-members-for-one-group)
- [Variation: one member for several groups](#variation-one-member-for-several-groups)
- [Constraints](#constraints)
- [Errors](#errors)

## Purpose

The lists of a group's writers are completed by searching the whole program for functions that store into the group's memory ([the search tool](../reference/driver.md#the-search-tool-bintzd-flow)). The search follows pointers through arguments, results, typed struct members and globals.

It cannot follow a pointer that is kept in a member **with no type**: a `void *` member of a table through which unrelated code later takes the pointer out. From there on the search does not know who gets the pointer.

A place where the search loses a pointer to a group's memory is not left as a silent limit. The build fails there, until the place is stated with `kept=`. The statement makes the boundary explicit: *here a pointer to memory of group G is kept in an untyped member, and the search stops on purpose*.

## Form

```
// @tzd kept=TYPE.MEMBER group=G
```

| Key | Value |
|---|---|
| `kept` | struct `TYPE` and its member `MEMBER`: one type name, one member name |
| `group` | the group whose memory the kept pointer points to (one name) |

It names its target and applies where it stands. It is written in the header that holds the kernel's lists, after the annotation that declares group `G`.

## What it does and does not do

It does:

- tell the search that losing the pointer at `TYPE.MEMBER` is known, so the build passes,
- appear in the search's report as a stated stop, so the stops can be listed and reviewed.

It does **not**:

- change any run-time check. Whoever takes the pointer out of the member and stores through it is checked like any other function: it holds group `G` or the kernel stops at the store.
- give anyone a permission,
- widen any bounds.

A `kept=` line therefore cannot make the kernel less safe at run time. What it gives up is the *advance* knowledge of who writes through that pointer: for those functions the list is completed by review and by the run-time stop, not by the search.

## Example

The kernel's sysctl tables keep a pointer to each setting in an untyped member, and generic handlers store through it:

```c
// @tzd variable=mmap_min_addr group=kernel_settings writer=proc_sys_call_handler,... onetime=proc_dointvec_minmax,...
// @tzd variable=kptr_restrict group=kernel_settings
// ...

// @tzd kept=ctl_table.data group=kernel_settings
```

- The variables are in group `kernel_settings`.
- Their addresses are stored in `struct ctl_table`'s `data` member, a `void *`.
- The handlers that take the address from the table and store through it are named in the group's lists.
- Without the `kept=` line the build fails: the search sees the address of a grouped variable go into `ctl_table.data` and cannot say who takes it out.
- With it, the build passes. Any function that is not in the lists and stores through a pointer taken from `ctl_table.data` is stopped at run time.

## Variation: several members for one group

A group's pointers may be kept in more than one place. Each is its own line:

```c
// @tzd kept=TYPE_A.private group=G
// @tzd kept=TYPE_B.data group=G
```

## Variation: one member for several groups

A generic member may keep pointers to memory of different groups. Each group is its own line with the same member:

```c
// @tzd kept=ctl_table.data group=kernel_settings
// @tzd kept=ctl_table.data group=other_settings
```

The same line twice is allowed and has no further effect.

## Constraints

- Kernel mode only.
- `kept=` takes `TYPE.MEMBER` exactly: no range (`..`), no path through further members.
- The member must be a pointer with no type (`void *`). A typed member needs no statement, because the search follows it; stating one is an error when the unit of the lists is compiled.
- Group `G` must be declared in the unit before the line.
- One group per line.
- The number of `kept=` lines is limited (256).

## Errors

| Message | Cause |
|---|---|
| `a @tzd kept= annotation is kept=TYPE.MEMBER group=G` | malformed: a range, a path, several groups |
| `@tzd kept=: kernel mode only` | used in a user program |
| `kept=T.M: no group G in this unit` | the group is not declared before the line |
| `too many @tzd kept= annotations` | |
| (search) a place it cannot follow, not stated | a pointer to group memory goes into an untyped member with no `kept=` line: the build fails and names the member |
