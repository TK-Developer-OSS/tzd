/* libc2d: the names of groups and who holds a group (task #120, #121).

   An annotation `// @tzd group=G writer=G1,G2 onetime=G3,G4` lists
   names.  A name is not a function: it is a group name, unique in the
   program.  A function has names: its own function name, and the group
   names given to it (`// @tzd group=N` on the function).  Here a name
   is an id -- the address of the one copy of its text in the program --
   and a function is its address.  Nothing below compares the text of a
   name.

   cc1tzd leaves two tables:
     section tzd_nm   { name, function, how, where }  the function has
                                                the name
     section tzd_gl   { group, name, kind }     the group lists the name
   A function holds group G when it is a writer of G (one of its names is
   listed as a writer, or G itself was given to it), or when it is
   onetime for G and the function that called it held G then.  The
   permission of a onetime function lasts for that one call and reaches
   that one function: what it calls needs to be listed as well.

   Who called: a function named by a group says so right before each of
   its calls (tzd_grant_set: the target and its own record, which lives
   in its frame); a named function takes it when it starts
   (tzd_grant_take), only when the call was to itself.  The record is
   per call: nothing is left over from an earlier call, and a function
   called by a function outside every group has no one behind it.  */
#include <d/pointer.h>
#include "sys.h"
#include "hold.h"

/* { name, function, how, where }: HOW 1 for the function's own name
   (WHERE: the place of its definition, an id), 2 for a group name given
   to it.  */
#define nm_rec tzd_nm_rec
struct gl_rec {
    const char *group;
    const char *name;
    tzd_size_t kind;        /* 1: writer, 2: onetime */
};
#define K_WRITER 1
#define K_ONETIME 2

extern const struct nm_rec __start_tzd_nm[] __attribute__((weak));
extern const struct nm_rec __stop_tzd_nm[] __attribute__((weak));
extern const struct gl_rec __start_tzd_gl[] __attribute__((weak));
extern const struct gl_rec __stop_tzd_gl[] __attribute__((weak));

static void put(const char *s, tzd_size_t n)
{
    tzd_sys_write(2, tzd_ptr_make((void *) s, n), n);
}

static void puts0(const char *s)
{
    tzd_size_t n = 0;
    while (s[n])
        n++;
    put(s, n);
}

/* ---- (group, function) -> kind, joined once from the two tables ---- */

struct pair {
    const char *group;      /* 0: free */
    const void *fn;
    tzd_size_t kind;
};
static struct pair *pairs;
static unsigned long pmask;
static int ready;

static void lock(void)
{
    tzd_lk_take(TZD_LK_NAMES);
}

static void unlock(void)
{
    tzd_lk_drop(TZD_LK_NAMES);
}

static unsigned long hash2(const void *a, const void *b)
{
    unsigned long x = (unsigned long) a * 0x9E3779B97F4A7C15ul;
    x ^= (unsigned long) b + 0x7F4A7C15ul + (x << 6) + (x >> 2);
    return x * 0xC2B2AE3D27D4EB4Ful >> 17;
}

static void pair_add(const char *group, const void *fn, tzd_size_t kind)
{
    unsigned long i = hash2(group, fn) & pmask;
    for (; pairs[i].group; i = (i + 1) & pmask)
        if (pairs[i].group == group && pairs[i].fn == fn) {
            pairs[i].kind |= kind;
            return;
        }
    pairs[i].group = group;
    pairs[i].fn = fn;
    pairs[i].kind = kind;
}

__attribute__((noreturn))
static void two_functions(const char *name)
{
    puts0("tzd: the name ");
    puts0(name);
    puts0(" in a writer= or onetime= list is not unique: it is the name "
          "of more than one function, or a group name and the name of a "
          "function that was not given it.  Give the functions their own "
          "group names (// @tzd group=NAME on the function) and list "
          "those\n");
    tzd_sys_exit(134);
}

/* The join.  Also: a listed name that is a function's own name names
   one function in the whole program.  */
static void build(void)
{
    const struct nm_rec *n, *n0 = __start_tzd_nm, *n1 = __stop_tzd_nm;
    const struct gl_rec *g, *g0 = __start_tzd_gl, *g1 = __stop_tzd_gl;
    unsigned long count = 0, size;
    if (!n0 || n0 >= n1) {
        ready = 1;
        return;
    }
    for (n = n0; n < n1; n++)
        if (n->name && n->fn && n->how == 2)
            count++;
    if (g0)
        for (g = g0; g < g1; g++) {
            const struct nm_rec *own = 0, *m;
            int given = 0, own_given = 0;
            if (!g->group || !g->name)
                continue;
            for (n = n0; n < n1; n++) {
                if (n->name != g->name || !n->fn)
                    continue;
                count++;
                if (n->how == 1) {
                    /* One definition compiled in several units (a
                       function in a header) is one function.  */
                    if (own && own->fn != n->fn && own->where != n->where)
                        two_functions(g->name);
                    own = n;
                } else
                    given = 1;
            }
            /* A group name given to functions is not also the own name
               of a function that was not given it.  */
            if (own && given) {
                for (m = n0; m < n1; m++)
                    if (m->name == g->name && m->how == 2
                        && m->fn == own->fn)
                        own_given = 1;
                if (!own_given)
                    two_functions(g->name);
            }
        }
    for (size = 64; size < count * 2 + 16; size <<= 1)
        ;
    pairs = tzd_sys_mmap_noreserve(size * sizeof *pairs);
    if (!pairs)
        tzd_trap("tzd: no memory for the table of groups\n");
    pmask = size - 1;
    /* A group name given to a function: the function is a writer of the
       group of that name.  */
    for (n = n0; n < n1; n++)
        if (n->name && n->fn && n->how == 2)
            pair_add(n->name, n->fn, K_WRITER);
    if (g0)
        for (g = g0; g < g1; g++) {
            if (!g->group || !g->name)
                continue;
            for (n = n0; n < n1; n++)
                if (n->name == g->name && n->fn)
                    pair_add(g->group, n->fn, g->kind);
        }
    __atomic_store_n(&ready, 1, __ATOMIC_RELEASE);
}

static tzd_size_t kind_of(const char *group, const void *fn)
{
    unsigned long i;
    if (!fn || !group)
        return 0;
    if (!__atomic_load_n(&ready, __ATOMIC_ACQUIRE)) {
        lock();
        if (!ready)
            build();
        unlock();
    }
    if (!pairs)
        return 0;
    for (i = hash2(group, fn) & pmask; pairs[i].group; i = (i + 1) & pmask)
        if (pairs[i].group == group && pairs[i].fn == fn)
            return pairs[i].kind;
    return 0;
}

/* Start-up: the tables are joined (and a name of two functions stops
   the program) before main, when the program has groups.  */
void tzd_names_check(void)
{
    if (!__start_tzd_gl || &__start_tzd_gl[0] >= &__stop_tzd_gl[0])
        return;
    lock();
    if (!ready)
        build();
    unlock();
}

/* No chain of calls is that deep with every function onetime; a longer
   one is refused.  */
#define DEPTH_MAX 4096

int tzd_holds(const char *gid, const struct tzd_who *who)
{
    unsigned long d;
    for (d = 0; who && d < DEPTH_MAX; who = who->by, d++) {
        tzd_size_t k = kind_of(gid, who->fn);
        if (k & K_WRITER)
            return 1;
        if (!(k & K_ONETIME))
            return 0;
    }
    return 0;
}

static void put_list(const char *gid, tzd_size_t kind)
{
    const struct gl_rec *g, *h;
    int any = 0;
    if (!__start_tzd_gl)
        return;
    for (g = __start_tzd_gl; g < __stop_tzd_gl; g++) {
        if (g->group != gid || g->kind != kind || !g->name)
            continue;
        /* Each unit lists the group: once is enough.  */
        for (h = __start_tzd_gl; h < g; h++)
            if (h->group == gid && h->kind == kind && h->name == g->name)
                break;
        if (h < g)
            continue;
        puts0(any ? "," : (kind == K_WRITER ? " writer=" : " onetime="));
        puts0(g->name);
        any = 1;
    }
}

/* The names of function FN, for the message of a stop: what a list
   would name it by.  */
static void put_names(const void *fn)
{
    const struct nm_rec *n, *m;
    int any = 0;
    if (!fn || !__start_tzd_nm)
        return;
    for (n = __start_tzd_nm; n < __stop_tzd_nm; n++) {
        if (n->fn != fn || !n->name)
            continue;
        for (m = __start_tzd_nm; m < n; m++)
            if (m->fn == fn && m->name == n->name)
                break;
        if (m < n)
            continue;
        puts0(any ? "," : " [its names: ");
        puts0(n->name);
        any = 1;
    }
    if (any)
        puts0("]");
}

/* Why WHO does not hold GID, for the message of a stop.  */
void tzd_holds_explain(const char *gid, const struct tzd_who *who)
{
    unsigned long d;
    puts0(" by ");
    if (!who)
        puts0("a part of the runtime, which acts for no function");
    else
        for (d = 0; ; d++) {
            puts0(who->name ? who->name : "a function");
            if (!(kind_of(gid, who->fn) & K_ONETIME)) {
                put_names(who->fn);
                puts0(", which is not named by group ");
                puts0(gid);
                break;
            }
            puts0(" (onetime)");
            if (!who->by || d >= DEPTH_MAX) {
                puts0(", not called by a function that holds group ");
                puts0(gid);
                break;
            }
            puts0(", called by ");
            who = who->by;
        }
    puts0(" (");
    puts0(gid);
    puts0(":");
    put_list(gid, K_WRITER);
    put_list(gid, K_ONETIME);
    puts0(")\n");
}

/* ---- the calls being made, per thread ---- */

/* A function that a group names says so right before each of its calls:
   the target, its own record, and where it stands on the stack (its
   stack pointer at the call, and its frame).  The function called takes
   that at its start, when it is the target and it stands where the
   callee of that call stands: right below the caller's stack pointer,
   or, compiled into the caller, in the caller's own frame.

   The place matters when a signal handler runs between the two: its
   frames lie below the interrupted one by the kernel's signal frame
   (more than a kilobyte), or on another stack.  A function called in
   the handler does not stand where the callee does and takes nothing;
   what the handler's own calls say is kept below the interrupted call's
   and is dropped when the stack is back above it.  So the calls being
   made are a short list ordered by stack pointer, not one variable.

   Threads are told apart by the thread pointer; no thread-local storage
   of our own (a program gets no TLS segment from the runtime).  One
   thread: a plain variable.  */
extern int tzd_mt;
#define NTHR 4096
#define NG 8
/* The arguments passed on the stack lie between the caller's stack
   pointer when it says so and the callee's frame; a call that passes
   more than this in memory gives its callee nothing.  */
#define GAP 512
struct grant {
    const void *target;
    const struct tzd_who *me;
    unsigned long sp;           /* the caller's stack pointer then */
    unsigned long cfa;          /* the caller's frame */
};
struct slot {
    unsigned long tp;
    int busy;                   /* being changed (a handler waits out) */
    unsigned n;
    struct grant g[NG];         /* by falling stack pointer */
};
static struct slot thr[NTHR], one;

static unsigned long self(void)
{
    unsigned long t;
    __asm__ volatile("mov %%fs:0,%0" : "=r"(t));
    return t;
}

/* The thread that is about to start the program's second thread says
   so (libd's clone, before it sets tzd_mt): the plain variable stays
   its own.  */
void tzd_grant_threads(void)
{
    if (!one.tp)
        one.tp = self();
}

static struct slot *slot(int make)
{
    unsigned long tp, i, k, z;
    /* One thread: the thread pointer is not read (libd's start-up runs
       here before there is one).  */
    if (!__atomic_load_n(&tzd_mt, __ATOMIC_ACQUIRE))
        return &one;
    tp = self();
    /* The first thread, from before there were others.  */
    if (one.tp == tp)
        return &one;
    for (i = (tp >> 6) & (NTHR - 1), k = 0; k < NTHR;
         i = (i + 1) & (NTHR - 1), k++) {
        z = __atomic_load_n(&thr[i].tp, __ATOMIC_ACQUIRE);
        if (z == tp)
            return &thr[i];
        if (z == 0) {
            if (!make)
                return 0;
            if (__atomic_compare_exchange_n(&thr[i].tp, &z, tp, 0,
                                            __ATOMIC_ACQ_REL,
                                            __ATOMIC_ACQUIRE))
                return &thr[i];
            if (z == tp)
                return &thr[i];
        }
    }
    if (make)
        tzd_trap("tzd: too many threads for the record of calls\n");
    return 0;
}

__attribute__((noinline))
void tzd_grant_set(const void *target, const struct tzd_who *me,
                   const void *frame)
{
    /* This function's frame starts at its caller's stack pointer.  */
    unsigned long sp = (unsigned long) __builtin_dwarf_cfa();
    struct slot *s = slot(1);
    unsigned n, i;
    /* A handler that interrupted a change says nothing: its callee
       holds nothing.  */
    if (s->busy)
        return;
    s->busy = 1;
    n = s->n;
    /* What was said at or below this stack pointer is over.  */
    while (n && s->g[n - 1].sp <= sp)
        n--;
    if (n == NG) {
        /* Full: the oldest goes (a call far up the stack to a function
           that takes nothing).  */
        for (i = 1; i < NG; i++)
            s->g[i - 1] = s->g[i];
        n--;
    }
    s->g[n].target = target;
    s->g[n].me = me;
    s->g[n].sp = sp;
    s->g[n].cfa = (unsigned long) frame;
    s->n = n + 1;
    s->busy = 0;
}

const struct tzd_who *tzd_grant_take(const void *fn, const void *frame)
{
    struct slot *s = slot(0);
    unsigned long c = (unsigned long) frame;
    const struct tzd_who *me = 0;
    unsigned i, k;
    if (!s || !s->n || s->busy)
        return 0;
    s->busy = 1;
    for (i = s->n; i-- > 0; ) {
        const struct grant *g = &s->g[i];
        if (g->target != fn)
            continue;
        /* Compiled into the caller: the same frame.  Called: right
           below the caller's stack pointer (16: stack alignment).  */
        if (c != g->cfa
            && !(c <= g->sp + 16 && g->sp + 16 - c <= GAP + 16))
            continue;
        {
            me = g->me;
            /* Taken: it was for one call.  */
            for (k = i + 1; k < s->n; k++)
                s->g[k - 1] = s->g[k];
            s->n--;
            break;
        }
    }
    s->busy = 0;
    return me;
}
