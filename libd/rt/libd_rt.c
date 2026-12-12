/* libd run-time roots (task #83), hand-lowered C like libc2d/src.

   Managed C cannot turn an integer into a pointer (spec 7): a pointer
   exists only with the bounds of the object it came from.  The few
   pointers that come from outside any object -- the initial stack the
   kernel builds (argv, envp, auxv), the thread pointer, the program's
   own ELF headers and TLS image, memory the kernel maps -- are made here,
   each with the size its source vouches for.  This file is the audit
   point for every such root; nothing else in libd makes a pointer from
   an address.  */
#include <d/pointer.h>
#include <d/shadow.h>

/* ---- the initial stack ---- */

static unsigned long *auxv;       /* pairs (type, value), ends with 0 */

static tzd_size_t str_size(const char *s)
{
    tzd_size_t n = 0;
    while (s[n])
        n++;
    return n + 1;
}

/* argv/envp: each slot bounded by its string's NUL, the array by its
   terminating null slot (as libc2d/src/main.c).  */
static tzd_ptr wrap_vector(char **v, tzd_size_t count)
{
    tzd_size_t i;
    for (i = 0; i < count; i++)
        tzd_sh_record(&v[i], tzd_ptr_make(v[i], str_size(v[i])));
    return tzd_ptr_make(v, (count + 1) * sizeof(char *));
}

unsigned long __tzd_aux(unsigned long type)
{
    unsigned long *a;
    for (a = auxv; a && a[0]; a += 2)
        if (a[0] == type)
            return a[1];
    return 0;
}

/* AT_RANDOM (16 bytes) and the like: an auxv address with a known size.  */
tzd_ptr __tzd_aux_mem(unsigned long type, tzd_size_t size)
{
    unsigned long v = __tzd_aux(type);
    return v ? tzd_ptr_make((void *) v, size) : tzd_ptr_null();
}

/* AT_EXECFN: a string on the initial stack.  */
tzd_ptr __tzd_aux_str(unsigned long type)
{
    unsigned long v = __tzd_aux(type);
    return v ? tzd_ptr_make((void *) v, str_size((const char *) v))
             : tzd_ptr_null();
}

/* ---- the program's ELF image ---- */

#define AT_PHDR 3
#define AT_PHENT 4
#define AT_PHNUM 5
#define PT_PHDR 6
#define PT_TLS 7

struct phdr64 {
    unsigned int p_type, p_flags;
    unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
};

static struct phdr64 *find_phdr(unsigned type, unsigned long *base)
{
    unsigned long ph = __tzd_aux(AT_PHDR), n = __tzd_aux(AT_PHNUM);
    unsigned long ent = __tzd_aux(AT_PHENT), i;
    struct phdr64 *t = 0;
    *base = 0;
    if (!ph || ent != sizeof(struct phdr64))
        return 0;
    for (i = 0; i < n; i++) {
        struct phdr64 *p = (struct phdr64 *) (ph + i * ent);
        if (p->p_type == PT_PHDR)
            *base = ph - p->p_vaddr;
        if (p->p_type == type)
            t = p;
    }
    return t;
}

/* The TLS initialization image (.tdata), p_filesz bytes; which = 0: the
   image; the numbers through __tzd_tls_info.  */
tzd_ptr __tzd_tls_image(void)
{
    unsigned long base;
    struct phdr64 *t = find_phdr(PT_TLS, &base);
    if (!t || !t->p_filesz)
        return tzd_ptr_null();
    return tzd_ptr_make((void *) (base + t->p_vaddr), t->p_filesz);
}

/* 0: image address (for alignment arithmetic only), 1: p_filesz,
   2: p_memsz, 3: p_align; all 0 without a PT_TLS segment.  */
unsigned long __tzd_tls_info(int which)
{
    unsigned long base;
    struct phdr64 *t = find_phdr(PT_TLS, &base);
    if (!t)
        return 0;
    switch (which) {
    case 0: return base + t->p_vaddr;
    case 1: return t->p_filesz;
    case 2: return t->p_memsz;
    default: return t->p_align;
    }
}

/* ---- the thread pointer and kernel-mapped memory ---- */

/* The calling thread's descriptor (x86-64: %fs:0 holds its own address),
   bounded by the descriptor's size.  */
tzd_ptr __tzd_thread_self(tzd_size_t size)
{
    unsigned long tp;
    __asm__ ("mov %%fs:0,%0" : "=r" (tp));
    return tzd_ptr_make((void *) tp, size);
}

/* The result of mmap/mremap/shmat: len bytes the kernel just mapped, or
   null for an error value (-4095..-1) or 0.  */
tzd_ptr __tzd_kmem(long addr, tzd_size_t len)
{
    if (!addr || (unsigned long) addr > -4096UL)
        return tzd_ptr_null();
    return tzd_ptr_make((void *) addr, len);
}

/* ---- constructors and destructors ---- */

extern void (*const __init_array_start[])(void) __attribute__((weak));
extern void (*const __init_array_end[])(void) __attribute__((weak));
extern void (*const __fini_array_start[])(void) __attribute__((weak));
extern void (*const __fini_array_end[])(void) __attribute__((weak));

void __tzd_run_init_array(void)
{
    void (*const *f)(void);
    tzd_reach_start();          /* the thread pointer is set by now */
    for (f = __init_array_start; f && f < __init_array_end; f++)
        (*f)();
}

void __tzd_run_fini_array(void)
{
    void (*const *f)(void) = __fini_array_end;
    while (f && f > __fini_array_start)
        (*--f)();
}

/* ---- process entry ---- */

extern int __tzd_main(int argc, tzd_ptr argv, tzd_ptr envp);
extern int __libc_start_main(int (*)(int, tzd_ptr, tzd_ptr), int, tzd_ptr,
                             tzd_ptr) __attribute__((noreturn));
extern void tzd_fn_init_static(void);
extern void tzd_hp_start(void);
/* Linked in only when a unit was compiled with -ftzd-mpx (libc2d mpx.c).  */
extern void tzd_mpx_init(void) __attribute__((weak));

/* `#pragma tzd arg_block` (libc2d/src/argblock.c): linked only then.  */
extern void tzd_arg_block(char **argv, tzd_size_t argc, char **envp,
                          tzd_size_t envc) __attribute__((weak));

void __tzd_libd_start(long *sp) __attribute__((noreturn, used));
void __tzd_libd_start(long *sp)
{
    int argc = (int) sp[0];
    char **argv = (char **) (sp + 1), **envp = argv + argc + 1;
    tzd_size_t envc = 0;
    tzd_ptr av, ev;
    if (tzd_mpx_init)
        tzd_mpx_init();
    while (envp[envc])
        envc++;
    auxv = (unsigned long *) (envp + envc + 1);
    tzd_sh_init_static();
    tzd_fn_init_static();
    tzd_hp_start();
    tzd_grp_check();
    av = wrap_vector(argv, (tzd_size_t) argc);
    ev = wrap_vector(envp, envc);
    if (tzd_arg_block)
        tzd_arg_block(argv, (tzd_size_t) argc, envp, envc);
    __libc_start_main(__tzd_main, argc, av, ev);
}

__asm__(
    ".text\n"
    ".globl _start\n"
    ".type _start,@function\n"
    "_start:\n"
    "  xor %ebp,%ebp\n"
    "  mov %rsp,%rdi\n"
    "  andq $-16,%rsp\n"
    "  call __tzd_libd_start\n"
    "  hlt\n");

/* PT_GNU_STACK's p_memsz (a requested default thread stack size), or 0.  */
unsigned long __tzd_stack_memsz(void)
{
    unsigned long base;
    struct phdr64 *t = find_phdr(0x6474e551 /* PT_GNU_STACK */, &base);
    return t ? t->p_memsz : 0;
}

/* The aux vector itself: an array of (type, value) pairs up to and
   including the terminating 0 type (getauxval reads it).  */
tzd_ptr __tzd_auxv(void)
{
    tzd_size_t n = 0;
    if (!auxv)
        return tzd_ptr_null();
    while (auxv[n])
        n += 2;
    return tzd_ptr_make(auxv, (n + 2) * sizeof *auxv);
}

/* The signal return trampoline (sa_restorer): rt_sigreturn.  */
__asm__(
    ".text\n"
    ".globl __restore_rt\n"
    ".type __restore_rt,@function\n"
    "__restore_rt:\n"
    "  mov $15,%rax\n"
    "  syscall\n");

/* A system call may write the n bytes at p (they passed the bounds check
   in tzd_sys.h): what the kernel puts there is plain bytes, like an
   integer store, so the heap granules count as written and the bounds
   entries of any pointer slots there are gone.  */
void __tzd_kwrote(tzd_ptr p, tzd_size_t n)
{
    if (p.addr && n) {
        tzd_hp_wrote(p.addr, n);
        tzd_sh_clear(p.addr, n);
    }
}

/* libd's own fail-stop with a message (an ioctl request or a prctl
   operation that has no rule): Managed C calls it with the message as a
   managed pointer; tzd_trap takes a native one.  */
void tzd_trap(const char *msg) __attribute__((noreturn));
void __tzd_stop(tzd_ptr msg) __attribute__((noreturn));
void __tzd_stop(tzd_ptr msg)
{
    tzd_size_t n = 0;
    if (!msg.addr)
        tzd_trap("libd: stop\n");
    do
        tzd_ptr_check(tzd_ptr_add(msg, (tzd_ptrdiff_t) n), 1);
    while (((const char *) msg.addr)[n++]);
    tzd_trap((const char *) msg.addr);
}

/* ---- threads (task #83 step 4) ---- */

/* __clone(func, stack, flags, arg, ptid, tls, ctid): musl's clone entry,
   with every argument always passed (libd's pthread_impl.h declares it
   without varargs).  The new task starts on STACK and calls func(arg)
   with arg as a managed pointer; its return value is the exit status of
   the task (SYS_exit).  Checked before the kernel sees them: the stack
   has room for the start record below its top, inside its bounds; the
   parent/child tid words and the thread pointer (CLONE_SETTLS: musl's
   struct pthread, whose first word is the self pointer) lie inside
   theirs.  Any CLONE_VM child shares the bounds table: from here on it
   is used with its locks (tzd_mt).  */
struct clone_start { int (*func)(tzd_ptr); tzd_ptr arg; };

long __tzd_clone_raw(unsigned long flags, unsigned long sp, unsigned long ptid,
                     unsigned long ctid, unsigned long tls);

__attribute__((noreturn, used)) void __tzd_clone_child(struct clone_start *s)
{
    long r = s->func(s->arg);
    for (;;)
        __asm__ volatile("syscall" : : "a"(60L), "D"(r) : "rcx", "r11", "memory");
}

static int in_bounds(tzd_ptr p, tzd_size_t n)
{
    unsigned long a = (unsigned long) p.addr, b = (unsigned long) p.base;
    return p.addr && a >= b && n <= p.size && a - b <= p.size - n;
}

#define T_CLONE_VM             0x00000100
#define T_CLONE_SETTLS         0x00080000
#define T_CLONE_PARENT_SETTID  0x00100000
#define T_CLONE_CHILD_CLEARTID 0x00200000
#define T_CLONE_CHILD_SETTID   0x01000000
#define T_CLONE_PIDFD          0x00001000

int __clone(int (*func)(tzd_ptr), tzd_ptr stack, int flags, tzd_ptr arg,
            tzd_ptr ptid, tzd_ptr tls, tzd_ptr ctid)
{
    unsigned long top = (unsigned long) stack.addr, sp;
    unsigned long base = (unsigned long) stack.base;
    struct clone_start *s;
    if (!func || !stack.addr || top < base || top - base > stack.size)
        tzd_trap("libd: clone: the stack is not inside its bounds\n");
    sp = ((top & -16UL) - sizeof *s) & -16UL;
    if (sp < base)
        tzd_trap("libd: clone: the stack is too small for the start record\n");
    if ((flags & (T_CLONE_PARENT_SETTID | T_CLONE_PIDFD)) && !in_bounds(ptid, 4))
        tzd_trap("libd: clone: the parent tid word is not inside its bounds\n");
    if ((flags & (T_CLONE_CHILD_SETTID | T_CLONE_CHILD_CLEARTID)) && !in_bounds(ctid, 4))
        tzd_trap("libd: clone: the child tid word is not inside its bounds\n");
    if ((flags & T_CLONE_SETTLS) && !in_bounds(tls, 8))
        tzd_trap("libd: clone: the thread pointer is not inside its bounds\n");
    s = (struct clone_start *) sp;
    s->func = func;
    s->arg = arg;
    if (flags & T_CLONE_VM) {
        tzd_grant_threads();
        __atomic_store_n(&tzd_mt, 1, __ATOMIC_RELEASE);
    }
    return (int) __tzd_clone_raw((unsigned long) (unsigned) flags, sp,
                                 (unsigned long) ptid.addr, (unsigned long) ctid.addr,
                                 (unsigned long) tls.addr);
}

/* clone(2) in x86-64 order: flags, newsp, parent_tid, child_tid, tls.
   The child starts with rsp = sp (16-aligned, the start record there).  */
__asm__(
    ".text\n"
    ".globl __tzd_clone_raw\n"
    ".type __tzd_clone_raw,@function\n"
    "__tzd_clone_raw:\n"
    "  mov %rcx,%r10\n"
    "  mov $56,%eax\n"
    "  syscall\n"
    "  test %rax,%rax\n"
    "  jnz 1f\n"
    "  xor %ebp,%ebp\n"
    "  mov %rsp,%rdi\n"
    "  call __tzd_clone_child\n"
    "  hlt\n"
    "1: ret\n");

/* A detached thread's last act: its stack and TLS block go away.  The
   pointers kept to objects there dangle (tzd_sh_gone), then munmap and
   exit run from registers only (musl's generic version jumps to one
   static stack shared by all threads).  */
__attribute__((noreturn)) void __tzd_unmap_exit(unsigned long a, unsigned long n);
__asm__(
    ".text\n"
    ".globl __tzd_unmap_exit\n"
    ".type __tzd_unmap_exit,@function\n"
    "__tzd_unmap_exit:\n"
    "  mov %rdi,%rdi\n"
    "  mov $11,%eax\n"
    "  syscall\n"
    "  xor %edi,%edi\n"
    "  mov $60,%eax\n"
    "  syscall\n"
    "  hlt\n");

__attribute__((noreturn)) void __unmapself(tzd_ptr base, tzd_size_t size)
{
    if (!in_bounds(base, size))
        tzd_trap("libd: __unmapself: the region is not inside its bounds\n");
    tzd_sh_gone(base.addr, size);
    __tzd_unmap_exit((unsigned long) base.addr, size);
}

/* munmap / shmdt: the bounds entries of the pointer slots in the region go
   with it (a later mapping at the same address must not inherit them).  */
void __tzd_kmem_gone(tzd_ptr p, tzd_size_t len)
{
    if (p.addr)
        tzd_sh_gone(p.addr, len);
}

/* mremap: the mapping moved from old (old_len) to addr (new_len); the
   bounds of the pointers stored in it move along.  */
tzd_ptr __tzd_kmem_moved(tzd_ptr old, tzd_size_t old_len, long addr,
                         tzd_size_t new_len)
{
    tzd_ptr p = __tzd_kmem(addr, new_len);
    if (p.addr && p.addr != old.addr) {
        tzd_sh_copy(p.addr, old.addr, old_len < new_len ? old_len : new_len);
        tzd_sh_clear(old.addr, old_len);
    }
    return p;
}

/* setjmp.S: a jmp_buf that does not hold the 200 bytes of the buffer.  */
void __tzd_jmpbuf_bad(void) __attribute__((noreturn, used));
void __tzd_jmpbuf_bad(void)
{
    tzd_trap("libd: jmp_buf is not inside its bounds (setjmp/longjmp)\n");
}

/* For the search that follows a group's pointers (pointer.h, TZD_FLOW):
   what the functions of this file and of setjmp.S do with a pointer.  */
TZD_FLOW("f __tzd_aux 1 0 __tzd_aux libd_rt.c\\n"
         "f __tzd_aux_mem 2 0 __tzd_aux_mem libd_rt.c\\n"
         "f __tzd_aux_str 1 0 __tzd_aux_str libd_rt.c\\n"
         "f __tzd_auxv 0 0 __tzd_auxv libd_rt.c\\n"
         "f __tzd_tls_image 0 0 __tzd_tls_image libd_rt.c\\n"
         "f __tzd_tls_info 1 0 __tzd_tls_info libd_rt.c\\n"
         "f __tzd_thread_self 1 0 __tzd_thread_self libd_rt.c\\n"
         "f __tzd_stack_memsz 0 0 __tzd_stack_memsz libd_rt.c\\n"
         "f __tzd_run_init_array 0 0 __tzd_run_init_array libd_rt.c\\n"
         "f __tzd_run_fini_array 0 0 __tzd_run_fini_array libd_rt.c\\n"
         "f __tzd_kmem 2 0 __tzd_kmem libd_rt.c\\n"
         "f __tzd_kmem_gone 2 0 __tzd_kmem_gone libd_rt.c\\n"
         "f __tzd_kmem_moved 4 0 __tzd_kmem_moved libd_rt.c\\n"
         /* Marks the bytes written; the caller checked the bounds.  */
         "f __tzd_kwrote 2 0 __tzd_kwrote libd_rt.c\\n"
         /* Reads the message inside the bounds it came with.  */
         "f __tzd_stop 1 0 __tzd_stop libd_rt.c\\n"
         "f __unmapself 2 0 __unmapself libd_rt.c\\n"
         "f __tzd_jmpbuf_bad 0 0 __tzd_jmpbuf_bad libd_rt.c\\n"
         /* The new task calls func (arg).  */
         "f __clone 7 0 __clone libd_rt.c\\n"
         "k 0 i\\n"
         "t P0 0\\n"
         "a P3 0 0\\n"
         /* setjmp.S: the buffer is filled and read by address only.  */
         "f setjmp 1 0 setjmp setjmp.S\\n"
         "f _setjmp 1 0 _setjmp setjmp.S\\n"
         "f __setjmp 1 0 __setjmp setjmp.S\\n"
         "f sigsetjmp 2 0 sigsetjmp setjmp.S\\n"
         "f __sigsetjmp 2 0 __sigsetjmp setjmp.S\\n"
         "f longjmp 2 0 longjmp setjmp.S\\n"
         "f _longjmp 2 0 _longjmp setjmp.S\\n"
         "f siglongjmp 2 0 siglongjmp setjmp.S\\n");
