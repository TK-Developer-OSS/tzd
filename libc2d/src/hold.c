/* libc2d: the runtime's tables and the program's signal handlers
   (task #130).

   The tables of the runtime (the reach ledger, the kept pointers to
   locals, the names, the functions, the heap) are changed under a lock.
   A signal handler runs on the thread it interrupts.  When that thread
   is inside a table, the handler's own checks and wipes need the same
   table: they would wait for a lock that their own thread has, for ever
   (bash, its SIGCHLD handler inside a wipe of the reach ledger).

   The rule: no handler of the program starts while its thread is inside
   a table of the runtime.  libd's sigaction gives the kernel
   __tzd_sig_entry for every handler of the program.  A signal that comes
   while the thread has a lock is kept: the signal and what the kernel
   says about it are put aside, every signal is blocked for the
   interrupted code, and __tzd_sig_entry returns.  When the thread leaves
   its last table, the signal is sent to it again with what the kernel
   said, and the thread's signal mask is put back: the handler starts
   there, from the kernel, as it would have.

   __tzd_sig_entry runs with every signal blocked, so one thread keeps at
   most one signal; the program's handler gets the mask the kernel would
   have given it (the mask of the interrupted code, the handler's
   sa_mask, the signal itself unless SA_NODEFER).  SA_RESETHAND is done
   here, when the handler really starts.

   Without libd the host's C library installs the handlers: nothing is
   kept back there, and the locks are plain (as host mode has no
   threads of its own either).  */
#include <d/pointer.h>
#include "sys.h"
#include "hold.h"

unsigned long tzd_lk[TZD_LK_N];     /* 0: free; else the thread that has it */

#ifndef TZD_LIBD

void tzd_lk_take(int k)
{
    while (__atomic_exchange_n(&tzd_lk[k], 1, __ATOMIC_ACQUIRE))
        __builtin_ia32_pause();
}

void tzd_lk_drop(int k)
{
    __atomic_store_n(&tzd_lk[k], 0, __ATOMIC_RELEASE);
}

#else

extern int tzd_mt;

static long sys4(long n, long a, long b, long c, long d)
{
    long r;
    register long r10 __asm__("r10") = d;
    __asm__ volatile ("syscall" : "=a"(r)
                      : "0"(n), "D"(a), "S"(b), "d"(c), "r"(r10)
                      : "rcx", "r11", "memory");
    return r;
}

/* The thread: its thread pointer; 1 while the program has one thread
   (libd's start-up runs here before there is a thread pointer).  */
static unsigned long me(void)
{
    unsigned long t;
    if (!__atomic_load_n(&tzd_mt, __ATOMIC_ACQUIRE))
        return 1;
    __asm__ volatile("mov %%fs:0,%0" : "=r"(t));
    return t;
}

static int inside(unsigned long id)
{
    int i;
    for (i = 0; i < TZD_LK_N; i++)
        if (__atomic_load_n(&tzd_lk[i], __ATOMIC_RELAXED) == id)
            return 1;
    return 0;
}

/* ---- the signals kept back ---- */

#define NKEPT 64
#define INFO_N 128                  /* the kernel's siginfo */
#define UC_MASK 296                 /* the signal mask in the kernel's ucontext */
struct kept {
    unsigned long id;               /* 0: free */
    unsigned long mask;             /* of the interrupted code */
    int sig;
    unsigned char info[INFO_N];
};
static struct kept kept[NKEPT];
static unsigned long waits;         /* threads with a signal kept */

/* Called with every signal blocked, on thread ID, inside a table.  */
static void keep(int sig, const void *info, void *uc, unsigned long id)
{
    unsigned long *um = (unsigned long *) ((char *) uc + UC_MASK), z;
    struct kept *s = 0;
    int i;
    for (i = 0; i < NKEPT && !s; i++) {
        z = 0;
        if (__atomic_compare_exchange_n(&kept[i].id, &z, id, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_RELAXED))
            s = &kept[i];
    }
    if (!s)
        tzd_trap("tzd: too many threads with a signal kept back\n");
    s->sig = sig;
    for (i = 0; i < INFO_N; i++)
        s->info[i] = ((const unsigned char *) info)[i];
    s->mask = *um;
    *um = ~0ul;                     /* until the thread is out of the table */
    __atomic_add_fetch(&waits, 1, __ATOMIC_ACQ_REL);
}

/* The thread dropped a lock and some thread has a signal kept.  */
static void kept_now(void)
{
    unsigned long id = me(), mask;
    unsigned char info[INFO_N];
    int i, k, sig;
    if (inside(id))
        return;
    for (i = 0; i < NKEPT; i++)
        if (__atomic_load_n(&kept[i].id, __ATOMIC_ACQUIRE) == id)
            break;
    if (i == NKEPT)
        return;
    /* Every signal is blocked on this thread since the signal was kept:
       nothing comes in between here.  */
    sig = kept[i].sig;
    mask = kept[i].mask;
    for (k = 0; k < INFO_N; k++)
        info[k] = kept[i].info[k];
    __atomic_sub_fetch(&waits, 1, __ATOMIC_ACQ_REL);
    __atomic_store_n(&kept[i].id, 0, __ATOMIC_RELEASE);
    /* rt_tgsigqueueinfo(getpid, gettid): to this thread, as the kernel
       sent it; then rt_sigprocmask(SIG_SETMASK): it is taken here.  */
    if (sys4(297, sys4(39, 0, 0, 0, 0), sys4(186, 0, 0, 0, 0), sig,
             (long) info) != 0)
        tzd_trap("tzd: a signal kept back could not be sent again\n");
    sys4(14, 2, (long) &mask, 0, 8);
}

void tzd_lk_take(int k)
{
    unsigned long id = me(), z;
    for (;;) {
        z = 0;
        if (__atomic_compare_exchange_n(&tzd_lk[k], &z, id, 0,
                                        __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
            return;
        if (z == id)
            tzd_trap("tzd: a table of the runtime is needed again by the "
                     "thread that is changing it\n");
        __builtin_ia32_pause();
    }
}

void tzd_lk_drop(int k)
{
    __atomic_store_n(&tzd_lk[k], 0, __ATOMIC_RELEASE);
    if (__atomic_load_n(&waits, __ATOMIC_ACQUIRE))
        kept_now();
}

/* ---- the handlers of the program (libd's sigaction) ---- */

#define T_SA_NODEFER   0x40000000ul
#define T_SA_RESETHAND 0x80000000ul
#define T_SA_RESTORER  0x04000000ul
#define NSIG_T 65
struct user {
    unsigned long h, flags, mask;
};
static struct user user[NSIG_T];
void __restore_rt(void);

/* The program's handler H of SIG with its sa_flags and sa_mask.  */
void __tzd_sig_user(int sig, unsigned long h, unsigned long flags,
                  unsigned long mask)
{
    if (sig < 1 || sig >= NSIG_T)
        return;
    __atomic_store_n(&user[sig].flags, flags, __ATOMIC_RELAXED);
    __atomic_store_n(&user[sig].mask, mask, __ATOMIC_RELAXED);
    __atomic_store_n(&user[sig].h, h, __ATOMIC_RELEASE);
}

/* What the kernel calls, with every signal blocked.  */
void __tzd_sig_entry(int sig, void *info, void *uc)
{
    unsigned long id = me(), h, fl, m;
    if (inside(id)) {
        keep(sig, info, uc, id);
        return;
    }
    if (sig < 1 || sig >= NSIG_T)
        return;
    h = __atomic_load_n(&user[sig].h, __ATOMIC_ACQUIRE);
    fl = __atomic_load_n(&user[sig].flags, __ATOMIC_RELAXED);
    if (h <= 1)
        return;
    if (fl & T_SA_RESETHAND) {
        /* rt_sigaction: the default action from here on.  */
        struct { unsigned long h, fl; void (*rest)(void); unsigned long m; }
            dfl = { 0, T_SA_RESTORER, __restore_rt, 0 };
        sys4(13, sig, (long) &dfl, 0, 8);
    }
    m = *(unsigned long *) ((char *) uc + UC_MASK)
        | __atomic_load_n(&user[sig].mask, __ATOMIC_RELAXED);
    if (!(fl & T_SA_NODEFER))
        m |= 1ul << (sig - 1);
    sys4(14, 2, (long) &m, 0, 8);
    ((void (*)(int, void *, void *)) h)(sig, info, uc);
}

#endif

/* For the search that follows a group's pointers (pointer.h, TZD_FLOW):
   the handler is kept as a number and started by the kernel's signal.  */
TZD_FLOW("f __tzd_sig_user 4 0 __tzd_sig_user hold.c\\n");
