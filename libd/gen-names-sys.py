#!/usr/bin/env python3
"""Gives libd's system-call helpers the names of the functions they work
for (task #124, after #121).

A pointer argument of a system call is checked in libd before its
address goes to the kernel (src/internal/tzd_sys.h: __tzd_sb, __tzd_ss;
src/tzd/tzd_sys.c: __tzd_siov, __tzd_smsg, ...).  The check is the
helper's: for a member with a declared reach, the helper must hold the
group.  A list names the public function (onetime=read, onetime=sendmsg,
onetime=printf), so each helper gets the names of the functions that
call it -- in every file its own copy, with the names of that file's
callers only.

Who calls the helpers is read from the flow records of the last build
(work/libd/obj/musl/*.o, section .tzd_flow), not from the source text.
The result is libd/names-sys.txt, one line per helper and file:

    <object name> <helper> <name>,<name>,...
    <object name> <public function> <its own name>

libd/build.sh gives each file its lines as `// @tzd function=<helper>
group=<names>` before the source is read.

Run it on a complete build (every file compiled), then build again:

    libd/build.sh; python3 libd/gen-names-sys.py; libd/build.sh
"""
import glob, importlib.machinery, importlib.util, os, sys

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
O = os.path.join(R, 'work/libd/obj/musl')
sys.dont_write_bytecode = True
ld = importlib.machinery.SourceFileLoader('tzd_flow', os.path.join(R, 'bin/tzd-flow'))
tf = importlib.util.module_from_spec(importlib.util.spec_from_loader('tzd_flow', ld))
ld.exec_module(tf)

p = tf.Prog()
unit = {}
for o in sorted(glob.glob(O + '/*.o')):
    before = set(p.fn)
    p.read(o)
    for fid in set(p.fn) - before:
        unit[fid] = os.path.basename(o)[:-2]
p.resolve()

SYS = 'tzd_tzd_sys.c'
helper = {fid for fid, f in p.fn.items()
          if f['where'].startswith('tzd_sys.h:') or unit[fid] == SYS}
callers = {}
for fid, f in p.fn.items():
    for c in f['calls'].values():
        if c in p.fn:
            callers.setdefault(c, set()).add(fid)

def names(fid):
    """The names a list may use for function FID: its own if it is a
    public function, and the names it was given; not the internal ones."""
    f = p.fn[fid]
    out = {n for n in f['names'] if not n.startswith('__') and n != '<init>'}
    if '@' in fid:
        out.discard(f['name'])
    return out

own = set()      # (file, public function): its name is given to a helper

def works_for(h):
    """The names of the functions that call helper H, through other
    helpers too."""
    out, seen, work = set(), {h}, [h]
    while work:
        for c in callers.get(work.pop(), ()):
            if c in seen:
                continue
            seen.add(c)
            if c in helper:
                work.append(c)
            else:
                out |= names(c)
                if p.fn[c]['name'] in names(c):
                    own.add((unit[c], p.fn[c]['name']))
    return out

lines = []
for h in sorted(helper, key=lambda h: (unit[h], p.fn[h]['name'])):
    ns = works_for(h)
    if ns:
        lines.append('%s %s %s' % (unit[h], p.fn[h]['name'], ','.join(sorted(ns))))
nh = len(lines)
# A name given to a helper is a group name: the public function of that
# name is given it too (names are unique, task #120).
lines += ['%s %s %s' % (u, n, n) for u, n in sorted(own)]
lines.sort()
open(os.path.join(R, 'libd/names-sys.txt'), 'w').write('\n'.join(lines) + '\n')
print('%d helpers named in %d files' % (nh, len({l.split()[0] for l in lines})),
      file=sys.stderr)
