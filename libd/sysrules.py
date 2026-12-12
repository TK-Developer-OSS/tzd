#!/usr/bin/env python3
"""libd (task #83): wrap the pointer arguments of musl's system calls in
the bounds checks of src/internal/tzd_sys.h, from a table of what each
system call reads or writes through each argument (x86_64 Linux).

    python3 libd/sysrules.py <musl tree> [files...]

A call is rewritten only where every pointer position has a rule; an
argument that is the constant 0 / NULL or a number stays as it is.  The
calls the table does not cover (ioctl, fcntl, mmap, ...) stay compile
errors (the plain __scc rejects pointers) and are converted by hand.
Re-running is harmless: an argument already wrapped is left alone.

Rule per argument position (after the system call number):
  None        an integer
  'S'         a NUL-terminated string
  'O'         one object of the pointer's type (sizeof *p)
  ('T', t)    one object of type t (for void * / arrays / compound literals)
  ('B', k)    a buffer whose size is argument k
  ('X', e)    a buffer whose size is the expression e ({k} = argument k)
  ('IOV', k)  an iovec array of argument k entries
  'MSG'       a struct msghdr
  'V'         a null-terminated string vector
"""
import re, sys, os

TS = ('T', 'struct timespec')
TV = ('T', 'struct timeval')
RU = ('X', '__TZD_SIZEOF_RUSAGE')
SIGSET = lambda k: ('B', k)

RULES = {
    # files and descriptors
    'read': [None, ('B', 2), None],
    'write': [None, ('B', 2), None],
    'pread': [None, ('B', 2), None, None],
    'pwrite': [None, ('B', 2), None, None],
    'pread64': [None, ('B', 2), None, None],
    'pwrite64': [None, ('B', 2), None, None],
    'readv': [None, ('IOV', 2), None],
    'writev': [None, ('IOV', 2), None],
    'preadv': [None, ('IOV', 2), None, None, None],
    'pwritev': [None, ('IOV', 2), None, None, None],
    'preadv2': [None, ('IOV', 2), None, None, None, None],
    'pwritev2': [None, ('IOV', 2), None, None, None, None],
    'open': ['S', None, None],
    'openat': [None, 'S', None, None],
    'creat': ['S', None],
    'getdents': [None, ('B', 2), None],
    'getdents64': [None, ('B', 2), None],
    'getcwd': [('B', 1), None],
    'chdir': ['S'], 'chroot': ['S'], 'rmdir': ['S'], 'unlink': ['S'],
    'acct': ['S'], 'swapoff': ['S'], 'swapon': ['S', None],
    'mkdir': ['S', None], 'mkdirat': [None, 'S', None],
    'mknod': ['S', None, None], 'mknodat': [None, 'S', None, None],
    'chmod': ['S', None], 'fchmodat': [None, 'S', None, None],
    'fchmodat2': [None, 'S', None, None],
    'chown': ['S', None, None], 'lchown': ['S', None, None],
    'fchownat': [None, 'S', None, None, None],
    'access': ['S', None], 'faccessat': [None, 'S', None],
    'faccessat2': [None, 'S', None, None],
    'link': ['S', 'S'], 'symlink': ['S', 'S'], 'rename': ['S', 'S'],
    'pivot_root': ['S', 'S'],
    'linkat': [None, 'S', None, 'S', None],
    'symlinkat': ['S', None, 'S'],
    'renameat': [None, 'S', None, 'S'],
    'renameat2': [None, 'S', None, 'S', None],
    'unlinkat': [None, 'S', None],
    'readlink': ['S', ('B', 2), None],
    'readlinkat': [None, 'S', ('B', 3), None],
    'truncate': ['S', None],
    'utimensat': [None, 'S', ('X', '2*sizeof(struct timespec)'), None],
    'utimes': ['S', ('X', '2*sizeof(struct timeval)')],
    'futimesat': [None, 'S', ('X', '2*sizeof(struct timeval)')],
    'fstat': [None, 'O'], 'stat': ['S', 'O'], 'lstat': ['S', 'O'],
    'fstatat': [None, 'S', 'O', None],
    'newfstatat': [None, 'S', 'O', None],
    'statx': [None, 'S', None, None, 'O'],
    'fstatfs': [None, 'O'], 'statfs': ['S', 'O'],
    'pipe': [('X', '2*sizeof(int)')], 'pipe2': [('X', '2*sizeof(int)'), None],
    'sendfile': [None, None, ('T', 'off_t'), None],
    'splice': [None, ('T', 'off_t'), None, ('T', 'off_t'), None, None],
    'copy_file_range': [None, ('T', 'off_t'), None, ('T', 'off_t'), None, None],
    'vmsplice': [None, ('IOV', 2), None, None],
    'memfd_create': ['S', None],
    'inotify_add_watch': [None, 'S', None],
    'fanotify_mark': [None, None, None, None, 'S'],
    'getxattr': ['S', 'S', ('B', 3), None], 'lgetxattr': ['S', 'S', ('B', 3), None],
    'fgetxattr': [None, 'S', ('B', 3), None],
    'listxattr': ['S', ('B', 2), None], 'llistxattr': ['S', ('B', 2), None],
    'flistxattr': [None, ('B', 2), None],
    'setxattr': ['S', 'S', ('B', 3), None, None], 'lsetxattr': ['S', 'S', ('B', 3), None, None],
    'fsetxattr': [None, 'S', ('B', 3), None, None],
    'removexattr': ['S', 'S'], 'lremovexattr': ['S', 'S'], 'fremovexattr': [None, 'S'],
    'umount2': ['S', None],
    'delete_module': ['S', None],
    'init_module': [('B', 1), None, 'S'],
    'finit_module': [None, 'S', None],
    'syslog': [None, ('B', 2), None],
    'sethostname': [('B', 1), None], 'setdomainname': [('B', 1), None],
    # processes
    'execve': ['S', 'V', 'V'],
    'execveat': [None, 'S', 'V', 'V', None],
    'wait4': [None, ('T', 'int'), None, RU],
    'waitid': [None, None, 'O', None, RU],
    'uname': ['O'], 'sysinfo': ['O'], 'times': ['O'],
    'getrlimit': [None, ('X', '2*sizeof(long)')],
    'setrlimit': [None, ('X', '2*sizeof(long)')],
    'prlimit64': [None, None, ('X', '2*sizeof(long long)'), ('X', '2*sizeof(long long)')],
    'getrusage': [None, RU],
    'getgroups': [None, ('X', '{0}*sizeof(gid_t)')],
    'setgroups': [None, ('X', '{0}*sizeof(gid_t)')],
    'getresuid': ['O', 'O', 'O'], 'getresgid': ['O', 'O', 'O'],
    'set_tid_address': [('T', 'int')],
    'sched_getaffinity': [None, None, ('B', 1)],
    'sched_setaffinity': [None, None, ('B', 1)],
    'sched_getparam': [None, ('T', 'struct sched_param')],
    'sched_setparam': [None, ('T', 'struct sched_param')],
    'sched_setscheduler': [None, None, ('T', 'struct sched_param')],
    'sched_rr_get_interval': [None, TS],
    'getcpu': [('T', 'unsigned'), ('T', 'unsigned'), None],
    'futex': [('T', 'int'), None, None, TS, ('T', 'int'), None],
    'set_robust_list': [('X', '3*sizeof(long)'), None],
    'get_robust_list': [None, ('T', 'void *'), ('T', 'size_t')],
    'getrandom': [('B', 1), None, None],
    # signals
    'rt_sigaction': [None, 'O', 'O', None],
    'rt_sigprocmask': [None, SIGSET(3), SIGSET(3), None],
    'rt_sigpending': [SIGSET(1), None],
    'rt_sigsuspend': [SIGSET(1), None],
    'rt_sigtimedwait': [SIGSET(3), 'O', TS, None],
    'rt_sigqueueinfo': [None, None, 'O'],
    'rt_tgsigqueueinfo': [None, None, None, 'O'],
    'sigaltstack': ['O', 'O'],
    'signalfd': [None, ('B', 2), None],
    'signalfd4': [None, ('B', 2), None, None],
    'getitimer': [None, ('T', 'struct itimerval')],
    'setitimer': [None, ('T', 'struct itimerval'), ('T', 'struct itimerval')],
    # time
    'clock_gettime': [None, TS], 'clock_getres': [None, TS],
    'clock_settime': [None, TS],
    'clock_nanosleep': [None, None, TS, TS],
    'nanosleep': [TS, TS],
    'gettimeofday': [TV, None], 'settimeofday': [TV, None],
    'clock_adjtime': [None, 'O'], 'adjtimex': ['O'],
    'timer_create': [None, 'O', ('T', 'int')],
    'timer_settime': [None, None, ('T', 'struct itimerspec'), ('T', 'struct itimerspec')],
    'timer_gettime': [None, ('T', 'struct itimerspec')],
    'timerfd_settime': [None, None, ('T', 'struct itimerspec'), ('T', 'struct itimerspec')],
    'timerfd_gettime': [None, ('T', 'struct itimerspec')],
    # polling
    'poll': [('X', '{1}*sizeof(struct pollfd)'), None, None],
    'ppoll': [('X', '{1}*sizeof(struct pollfd)'), None, TS, ('B', 4), None],
    'epoll_wait': [None, ('X', '{2}*sizeof(struct epoll_event)'), None, None],
    'epoll_pwait': [None, ('X', '{2}*sizeof(struct epoll_event)'), None, None, ('B', 5), None],
    'epoll_ctl': [None, None, None, 'O'],
    'select': [None, ('X', '(({0})+7)/8'), ('X', '(({0})+7)/8'), ('X', '(({0})+7)/8'), TV],
    'pselect6': [None, ('X', '(({0})+7)/8'), ('X', '(({0})+7)/8'), ('X', '(({0})+7)/8'), TS,
                 ('X', '2*sizeof(long)')],
    # memory (the region must lie inside the object it is part of)
    'munmap': [('B', 1), None],
    'mprotect': [('B', 1), None, None],
    'madvise': [('B', 1), None, None],
    'mlock': [('B', 1), None], 'munlock': [('B', 1), None],
    'mlock2': [('B', 1), None, None],
    'msync': [('B', 1), None, None],
    'mincore': [('B', 1), None, ('X', '({1}+4095)/4096')],
    # IPC
    'msgsnd': [None, ('X', 'sizeof(long)+{2}'), None, None],
    'msgrcv': [None, ('X', 'sizeof(long)+{2}'), None, None, None],
    'semop': [None, ('X', '{2}*sizeof(struct sembuf)'), None],
    'semtimedop': [None, ('X', '{2}*sizeof(struct sembuf)'), None, TS],
    'msgctl': [None, None, 'O'],
    'shmctl': [None, None, 'O'],
    'mq_open': ['S', None, None, 'O'],
    'mq_unlink': ['S'],
    'mq_timedsend': [None, ('B', 2), None, None, TS],
    'mq_timedreceive': [None, ('B', 2), None, ('T', 'unsigned'), TS],
    'mq_getsetattr': [None, 'O', 'O'],
    'mq_notify': [None, 'O'],
    # ioctl inside libd: a typed object (&wsz, &pty); ioctl() itself is
    # converted by hand (src/misc/ioctl.c)
    'ioctl': [None, None, 'O'],
    # sockets (socketcall macros: always six arguments)
    'bind': [None, ('B', 2), None, None, None, None],
    'connect': [None, ('B', 2), None, None, None, None],
    'accept': [None, ('X', '({2} ? *{2} : 0)'), ('T', 'socklen_t'), None, None, None],
    'accept4': [None, ('X', '({2} ? *{2} : 0)'), ('T', 'socklen_t'), None, None, None],
    'getsockname': [None, ('X', '({2} ? *{2} : 0)'), ('T', 'socklen_t'), None, None, None],
    'getpeername': [None, ('X', '({2} ? *{2} : 0)'), ('T', 'socklen_t'), None, None, None],
    'sendto': [None, ('B', 2), None, None, ('B', 5), None],
    'recvfrom': [None, ('B', 2), None, None, ('X', '({5} ? *{5} : 0)'), ('T', 'socklen_t')],
    'getsockopt': [None, None, None, ('X', '({4} ? *{4} : 0)'), ('T', 'socklen_t'), None],
    'setsockopt': [None, None, None, ('B', 4), None, None],
    'socketpair': [None, None, None, ('X', '2*sizeof(int)'), None, None],
    'sendmsg': [None, 'MSG', None, None, None, None],
    'recvmsg': [None, 'MSG', None, None, None, None],
}

CALL = re.compile(r'\b(__syscall_cp|syscall_cp|__syscall|syscall)\s*\(\s*SYS_(\w+)\s*,'
                  r'|\b(__socketcall_cp|__socketcall|socketcall_cp|socketcall)\s*\(\s*(\w+)\s*,')
WRAPPED = re.compile(r'^\s*__S(B|O|OT|S|V|IOV|MSG)\s*\(')
INTLIT = re.compile(r'^\s*(0|NULL|[0-9][0-9xXa-fA-FuUlL]*|-?[0-9]+)\s*$')


def split_args(s, i):
    """s[i:] starts right after the '(' ... ',' of the call: return the list
    of argument strings and the index of the closing ')'."""
    args, depth, cur, j = [], 0, '', i
    while j < len(s):
        c = s[j]
        if c in '"\'':
            q, k = c, j + 1
            while s[k] != q:
                k += 2 if s[k] == '\\' else 1
            cur += s[j:k + 1]; j = k + 1; continue
        if c in '([{':
            depth += 1
        elif c in ')]}':
            if depth == 0:
                args.append(cur); return args, j
            depth -= 1
        elif c == ',' and depth == 0:
            args.append(cur); cur = ''; j += 1; continue
        cur += c; j += 1
    raise ValueError('unbalanced call')


def wrap(rule, a, args):
    if rule is None or WRAPPED.match(a) or INTLIT.match(a):
        return a
    lead = a[:len(a) - len(a.lstrip())]; e = a.strip()
    if rule == 'S':
        return f'{lead}__SS({e})'
    if rule == 'O':
        return f'{lead}__SO({e})'
    if rule == 'V':
        return f'{lead}__SV({e})'
    if rule == 'MSG':
        return f'{lead}__SMSG({e})'
    kind, v = rule
    if kind == 'T':
        return f'{lead}__SOT({e}, {v})'
    if kind == 'B':
        return f'{lead}__SB({e}, {args[v].strip()})'
    if kind == 'IOV':
        return f'{lead}__SIOV({e}, {args[v].strip()})'
    if kind == 'X':
        size = re.sub(r'\{(\d)\}', lambda m: '(' + args[int(m.group(1))].strip() + ')', v)
        return f'{lead}__SB({e}, {size})'
    raise ValueError(rule)


def rewrite(src):
    out, pos, n = [], 0, 0
    for m in CALL.finditer(src):
        if m.start() < pos:
            continue
        name = m.group(2) or m.group(4)
        rules = RULES.get(name)
        if rules is None:
            continue
        args, close = split_args(src, m.end())
        new = [wrap(rules[k] if k < len(rules) else None, a, args) for k, a in enumerate(args)]
        if new != args:
            n += 1
        out.append(src[pos:m.end()]); out.append(','.join(new)); pos = close
    out.append(src[pos:])
    return ''.join(out), n


def main():
    tree = sys.argv[1]
    files = sys.argv[2:]
    if not files:
        for d, _, fs in os.walk(os.path.join(tree, 'src')):
            if '/ldso' in d or '/malloc' in d:
                continue
            files += [os.path.join(d, f) for f in fs if f.endswith(('.c', '.h'))]
    total = 0
    for f in sorted(files):
        s = open(f).read()
        t, n = rewrite(s)
        if n:
            open(f, 'w').write(t); total += n
            print(f'{n:3d} {os.path.relpath(f, tree)}')
    print(f'{total} calls rewritten')


if __name__ == '__main__':
    main()
