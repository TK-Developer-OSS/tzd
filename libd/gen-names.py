#!/usr/bin/env python3
"""Gives libd's functions the group names of the public functions they
work for (task #121).

A writer=/onetime= list names a function of libd by its public name
(onetime=strcat, onetime=snprintf).  The functions that do the work
below it (strcat: strcpy, strlen, __stpcpy; snprintf: vsnprintf,
vfprintf, printf_core, out, __fwritex, sn_write, memcpy, ...) are one
level deeper each, and every level is written down: this script reads
the calls in the sources listed below and writes, right before each such
function,

    // @tzd group=<the public functions it works for>

In these files a `// @tzd group=` line before a function belongs to this
script (it is rewritten on every run); what the calls in the source do
not show is in the tables here.  The runtime's memcpy/memmove/memset,
which the glue forwards to, get theirs in libd/names-forward.h.

    python3 libd/gen-names.py        (then libd/build.sh --retry)
"""
import glob, os, re, sys

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
M = os.path.join(R, 'work/libd/musl')

STDIO = '''printf fprintf sprintf snprintf vprintf vfprintf vsprintf vsnprintf
dprintf vdprintf asprintf vasprintf fwrite fputs puts fread fgets getdelim
getline sscanf vsscanf vfscanf scanf fscanf vscanf perror __towrite __toread
__uflow __overflow __stdio_write __stdout_write __stdio_read'''.split()
STDLIB = 'strtol strtod atoi atol atoll atof bsearch'.split()
INTERNAL = 'shgetc intscan floatscan'.split()
files = sorted(f for f in glob.glob(M + '/src/string/*.c')
               if os.path.basename(f) not in ('memcpy.c', 'memmove.c', 'memset.c'))
files += sorted(glob.glob(M + '/src/multibyte/*.c'))
files += [M + '/src/stdio/%s.c' % n for n in STDIO]
files += [M + '/src/stdlib/%s.c' % n for n in STDLIB]
files += [M + '/src/internal/%s.c' % n for n in INTERNAL]
# Functions that fill a buffer of the caller with the functions above.
files += [M + '/src/misc/mntent.c']
files.append(M + '/src/tzd/glue.c')

# The glue forwards to the runtime's functions of these names.
FORWARD = {'memcpy': 'tzd_memcpy', 'memmove': 'tzd_memmove', 'memset': 'tzd_memset',
           'qsort': None, 'qsort_r': None}
# Not followed: they hand out or take back memory, and do not work on
# the caller's.
SKIP = {'malloc', 'calloc', 'realloc', 'free', 'aligned_alloc', 'memalign',
        'reallocarray', 'posix_memalign'}
# Calls the text does not show: through a stream's write/read member,
# and inside macros.
EDGES = {'__fwritex': ['__stdio_write', '__stdout_write', 'sn_write'],
         '__overflow': ['__stdio_write', '__stdout_write', 'sn_write'],
         '__uflow': ['__stdio_read', 'string_read']}
MACROS = {'putc_unlocked': '__overflow', 'getc_unlocked': '__uflow',
          'shgetc': '__shgetc'}

head = re.compile(r'^(static\s+)?(?:[\w\*\s]+?[\s\*])(\w+)\s*\(([^;{]*)\)\s*(\{.*)?$')
tag = re.compile(r'^// @tzd group=[\w,-]+$')
src, defs, at, static, alias, calls = {}, {}, {}, set(), {}, {}
for f in files:
    L = [l for l in open(f).read().split('\n')]
    # drop what an earlier run wrote
    L = [l for i, l in enumerate(L)
         if not (tag.match(l) and i + 1 < len(L)
                 and re.match(r'^[A-Za-z_][^;{}]*\(', L[i + 1]))]
    src[f] = L
    i = 0
    while i < len(L):
        l = L[i]
        m = re.match(r'\s*weak_alias\((\w+),\s*(\w+)\)', l)
        if m:
            alias.setdefault(m.group(1), set()).add(m.group(2))
        # a head over several lines: read as one, the tag goes before
        # its first line
        k = i
        if re.match(r'^[A-Za-z_][^;{}()]*\([^;{})]*,\s*$', l):
            while k + 1 < len(L) and not L[k].rstrip().endswith(')') and k - i < 6:
                k += 1
                l = l.rstrip() + ' ' + L[k].strip()
        m = head.match(l)
        if m and not l.rstrip().endswith(';'):
            name = m.group(2)
            # a static function is that file's
            key = f + ':' + name if m.group(1) else name
            if '{' in l and l.count('{') == l.count('}'):
                body, j = l[l.index('{'):], i
            elif '{' in l or (k + 1 < len(L) and L[k + 1].strip() == '{'):
                j = st = k + 1 if '{' in l else k + 2
                while j < len(L) and L[j] != '}':
                    j += 1
                body = '\n'.join(L[st:j])
            else:
                i += 1
                continue
            if key in defs:
                sys.exit('two functions named %s in the files read: %s, %s'
                         % (name, defs[key], f))
            defs[key], at[key] = f, i
            if m.group(1):
                static.add(key)
            calls[key] = set(re.findall(r'\b(\w+)\s*\(', body))
            i = j
        i += 1

real = {n: a for a, ns in alias.items() for n in ns}
statics = {}
for k in static:
    statics.setdefault(k.split(':')[-1], []).append(k)

def find(x, f):
    """The function that the name X means in file F (None: not read)."""
    x = real.get(x, x)
    if f + ':' + x in defs:
        return f + ':' + x
    return x if x in defs else None

for n in calls:
    f = defs[n]
    c = {find(MACROS.get(x, x), f) for x in calls[n]}
    for x in EDGES.get(n, []):
        # a handler is a static function of another file
        to = [x] if x in defs else statics.get(x, [])
        if len(to) != 1:
            sys.exit('%s -> %s: not one function in the files read' % (n, x))
        c.add(to[0])
    calls[n] = {x for x in c if x and x != n and x not in SKIP}

def closure(n, seen):
    for c in calls[n]:
        if c not in seen:
            seen.add(c)
            closure(c, seen)
    return seen

names = {}
for p in sorted(defs):
    if p in static or p in SKIP:
        continue
    r = closure(p, set())
    # The names a list may use for P: its own and its aliases (not the
    # internal ones).
    pub = sorted(n for n in {p} | alias.get(p, set()) if not n.startswith('__'))
    if p in FORWARD:
        names.setdefault(p, set()).add(p)
    if not r:
        continue
    for pn in pub:
        for f in r | {p}:
            names.setdefault(f, set()).add(pn)

for f, L in src.items():
    ins = sorted(((at[n], n) for n in names if defs[n] == f), reverse=True)
    for i, n in ins:
        L.insert(i, '// @tzd group=' + ','.join(sorted(names[n])))
    new = '\n'.join(L)
    if new != open(f).read():
        open(f, 'w').write(new)
        print(os.path.relpath(f, M))

out = ['/* Generated by libd/gen-names.py: do not edit.  The runtime functions',
       '   that libd\'s glue forwards to have the names of the glue function',
       '   (task #121).  */']
for f in sorted(FORWARD):
    if FORWARD[f] and f in names:
        out.append('// @tzd function=%s group=%s' % (FORWARD[f], ','.join(sorted(names[f]))))
open(os.path.join(R, 'libd/names-forward.h'), 'w').write('\n'.join(out) + '\n')
print('%d functions named' % len(names), file=sys.stderr)
