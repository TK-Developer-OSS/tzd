# Reference: driver and options

[TzD documentation](../README.md) › Reference › Driver and options

## Contents

- [The driver, bin/tzd](#the-driver-bintzd)
- [Language modes: .c and .d](#language-modes-c-and-d)
- [Which C library](#which-c-library)
- [Driver options](#driver-options)
- [Compiler options](#compiler-options)
- [Predefined macros](#predefined-macros)
- [What the driver checks after linking](#what-the-driver-checks-after-linking)
- [The search tool, bin/tzd-flow](#the-search-tool-bintzd-flow)
- [Environment variables](#environment-variables)
- [Exit status](#exit-status)

## The driver, bin/tzd

```sh
bin/tzd hello.c -o hello      # Managed C
bin/tzd hello.d -o hello      # TzD with the extensions
bin/tzd -c part.c -o part.o   # compile only
bin/tzd part.o main.o -o prog # link, then check the program
```

`bin/tzd` is a wrapper around GCC's driver (`xgcc`) built with the TzD front end. It:

1. sends every `.c` and `.d` source through `cc1tzd` (never through GCC's C front end),
2. selects the headers and the C library (below),
3. passes all other options to GCC unchanged (`-O2`, `-g`, `-I`, `-D`, `-include`, ...),
4. when it links, checks the finished program and removes it if a rule is broken ([below](#what-the-driver-checks-after-linking)).

Constraint: a file compiled by plain GCC and a file compiled by `cc1tzd` do not share a calling convention for functions that take or return pointers. Mixed programs link only through the stated boundaries (`--host`, [`-ftzd-native=`](#compiler-options)).

## Language modes: .c and .d

| Extension | Mode | Meaning |
|---|---|---|
| `.c` | Managed C | C with the run-time checks. `bool`, `string`, `null`, `class` stay ordinary identifiers. |
| `.d` | TzD | the same checks, plus the extension keywords (`string`, `bool`, `true`, `false`, `null`). Implicit conversion between integers and pointers is an error. |

Both modes use one front end, one runtime and one ABI. A `.c` object and a `.d` object link together and call each other.

Constraint: `.d` is also the extension of the D language. Tools must not assume a `.d` file is D source.

## Which C library

| Option | Headers | Library | Use |
|---|---|---|---|
| (none) | `include/`, `libc2d/include/` | libc2d in front of the host libc | small programs, the tests |
| `--nolibc` | the same | libc2d only, own `_start`, no glibc | freestanding checks |
| `--libd` | libd's headers | libd: musl compiled by `cc1tzd`, static | the scratch system: no host library behind the program at all |
| `--host` | the host's system headers | libc2d and the host libc through the raw-C boundary | large existing programs (Apache 1.3) |

Rules of the raw-C boundary (`--host`):

- Declarations from system headers keep native pointers and native layouts.
- A managed pointer passed to a host function is passed as its address.
- A pointer returned by a host function has **no default bounds**. The compiler has a table of rules for known functions (a string, an object of a known size, memory inside an argument, ...). A host function that returns a pointer and has no rule is a compile error.
- Calls with a buffer and a length (`read`, `fgets`, `snprintf`, ...) check the length against the buffer's bounds before the call.
- The ISO C string and memory functions and `malloc`/`free` are redirected to libc2d's checked versions.

With `--libd` there is no boundary: the library is Managed C like the program, and its functions are checked like the program's.

## Driver options

| Option | Meaning |
|---|---|
| `--nolibc`, `--libd`, `--host` | the C library, [above](#which-c-library) |
| `--reach-limit=N` | (link) how many members with a declared reach may be open at one time in the program. Default 163840. When the program opens more, it stops. See [Member reach](../annotations/member-reach.md#the-ledger-and-its-limit). |

Constraint: `--reach-limit` takes a decimal number; anything else is an error of the driver.

## Compiler options

| Option | Meaning | Status |
|---|---|---|
| `-ftzd-kernel` | [Kernel mode](kernel-mode.md): real addresses are allowed and get their bounds from the kernel runtime; annotations for kernel memory are accepted. | in use for the Linux 6.12 build |
| `-ftzd-native=FILE` | FILE lists functions (one name a line) that use the native C calling convention, for example functions written in assembly. | in use for the kernel |
| `-ftzd-export-names` | library code: every public function of the unit is named by its own name, so a program's `writer=` or `onetime=` list may name it. | used to build libd |
| `-ftzd-delegate-unit` | library code (libc2d's Managed C parts): the unit's own stores are not tested against write groups; its callers test the pointer arguments. Such a unit cannot declare a write group. | used to build libc2d |
| `-ftzd-strpart` | a `char` pointer returned from a function that points into a heap block right after a written NUL starts a *part*: its lower bound is that position. | experimental, off by default |
| `-ftzd-mpx` | check bounds with Intel MPX instructions instead of compare and branch. User programs only. The program stops at start-up when the CPU or the OS has no MPX. | experimental, not measured on real hardware |
| `-ftzd-dump-tokens` | print the token stream instead of compiling. | debugging aid |

All of GCC's own options pass through. Options that would remove a check do not exist: there is no flag that turns bounds checking off.

## Predefined macros

| Macro | Defined when |
|---|---|
| `__TZD__` | always |
| `__TZD_D__` | the unit is a `.d` file |
| `__NO_INLINE__`, `__NO_CTYPE` | `--host`: glibc then emits no inline bodies and no ctype table macros, so every such call is a checked call |

Use `#ifdef __TZD__` for the rare line that must differ.

## What the driver checks after linking

After a successful link `bin/tzd` reads the program's tables and deletes the output when one of these fails:

1. **One group, one list.** Every unit that annotates group `G` with lists must give the same `writer=` and `onetime=` lists.

   ```
   tzd: group cfg has different lists in different translation units: cfg:load;memset and cfg:load,save;memset
   ```

2. **A name is unique.** A name in a list is the own name of one function only, and not both a group name given to functions and the own name of a function that was not given it. One definition in a header compiled in several units counts as one function.

   ```
   tzd: the name load in a writer= or onetime= list is not unique: ...
   ```

3. **The search.** `bin/tzd-flow` looks for functions that can reach past a member with a declared reach and are not named by its group ([below](#the-search-tool-bintzd-flow)).

The same checks run again when the program starts (in the runtime). A program linked around the driver stops at start-up.

## The search tool, bin/tzd-flow

Every function compiled by `cc1tzd` records where its pointers come from and where they go (arguments, results, struct members, globals, locals, variable arguments, function pointers) in a section that is not loaded, `.tzd_flow`. `bin/tzd-flow` joins the records of the whole program.

```sh
bin/tzd-flow PROGRAM                 # report
bin/tzd-flow --why PROGRAM           # also print one way the pointer gets there
bin/tzd-flow --with=G:writer=G1 PROGRAM      # the report as it would be with G1 added to the writers
bin/tzd-flow --with=G:onetime=G3 PROGRAM     # ... with G3 added to onetime
bin/tzd-flow --group=G PROGRAM       # one group only
bin/tzd-flow --all --strict vmlinux.o        # kernel: every group, fail on a place it cannot follow
```

A line of the report:

```
tzd-flow: group names: put_at (b.c:6) may reach past a member and is not named by the group
```

Rules:

- The search errs on the wide side. Members are told apart by struct and member name, not by object, so it can name a function that never gets the pointer in practice. It does not miss one that does, inside what it can follow.
- **Where it cannot follow a pointer, the link fails**: the pointer is passed to a function that `cc1tzd` did not compile, or to a call through a function pointer for which no function is found. Naming the function in the group states that it is meant.
- A `onetime=` function that no holder of the group ever calls is listed too: the permission cannot get to it.
- The search does not replace the run-time check. A function it did not name still stops when it stores.

## Environment variables

| Variable | Meaning |
|---|---|
| `TZD_GCC` | the directory holding `xgcc` and `cc1tzd` (default `work/build-c/gcc`) |
| `TZD_FLOW=list` | the search only lists the places it cannot follow; the link does not fail on them |
| `TZD_FLOW=off` | no search at link time |

## Exit status

| Status | Meaning |
|---|---|
| 0 | the program ran to the end |
| 134 | the program was stopped by a check (the runtime calls `abort` after the message) |
| other | the program's own exit status |

The driver itself returns GCC's status, or 1 when a check after linking fails (and the output file is removed).
