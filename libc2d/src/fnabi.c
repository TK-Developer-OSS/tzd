/* Function-pointer interface registry (task #61, resolving #22).

   A function pointer erased to the generic void(*)(void) of a dispatch
   table (OpenSSL's OSSL_DISPATCH) carries no type at run time, so a cast
   back to a typed pointer cannot be checked by the compiler.  cc1tzd emits

     tzd_fn_reg(fn, id)     where a named function is erased to the generic
                            type: record fn's real interface id; and
     tzd_fn_check(fn, id)   at __tzd_fncast(T, fn): fn must have been
                            registered with id == id(T), else trap.

   id is a hash of the signature, computed identically by cc1tzd at every
   site (same function type -> same id).  Registration is ground truth: it
   happens only for a named function, whose declared signature is known, so
   the table never holds a forged interface.  A generic pointer that was
   never registered (host origin, bytes overwritten, wrong dispatch id) is
   not found and traps -- bounds-style fail-stop, no guessing (security
   first).  Keyed by the function address; open addressing, mmap-backed,
   doubled and rehashed when it fills; safe with threads (below).  */
#include <d/pointer.h>
#include "sys.h"
#include "hold.h"

void tzd_trap(const char *msg) __attribute__((noreturn));

typedef struct { const void *fn; unsigned long id; } fn_ent;

/* Threads (task #83 step 4): a table is {cap, entries}; the current one
   is published through fn_cur.  Lookups take no lock: an entry's id is
   written before its fn (release), so a reader that finds fn finds its
   id.  Registration is serialized by the lock TZD_LK_FN; growing publishes a new
   table and keeps the old one mapped (a reader may still be walking it;
   all the old tables together are smaller than the current one).  */
typedef struct { tzd_size_t cap; fn_ent ent[]; } fn_table;
static fn_table *fn_cur;
static tzd_size_t fn_cnt;

/* Mix the address so aligned function entry points spread across the table. */
static tzd_size_t fn_hash(const void *fn)
{
    tzd_size_t x = (tzd_size_t) fn;
    x ^= x >> 33; x *= 0xff51afd7ed558ccdUL;
    x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53UL;
    x ^= x >> 33;
    return x;
}

/* The entry for fn in T, or the first empty slot on its probe chain. */
static fn_ent *fn_slot(fn_table *t, const void *fn)
{
    tzd_size_t mask = t->cap - 1;
    tzd_size_t i = fn_hash(fn) & mask;
    for (;;) {
        const void *f = __atomic_load_n(&t->ent[i].fn, __ATOMIC_ACQUIRE);
        if (!f || f == fn)
            return &t->ent[i];
        i = (i + 1) & mask;
    }
}

static void fn_put(fn_ent *e, const void *fn, unsigned long id)
{
    e->id = id;
    __atomic_store_n(&e->fn, fn, __ATOMIC_RELEASE);
}

static void fn_grow(void)
{
    fn_table *old = fn_cur;
    tzd_size_t ocap = old ? old->cap : 0, i;
    tzd_size_t ncap = ocap ? ocap * 2 : 1024;
    fn_table *nt = (fn_table *) tzd_sys_mmap(sizeof *nt + ncap * sizeof(fn_ent));
    if (!nt)
        tzd_trap("libc2d: cannot map the function interface table (task #61)\n");
    nt->cap = ncap;
    fn_cnt = 0;
    for (i = 0; i < ocap; i++)
        if (old->ent[i].fn) {
            fn_put(fn_slot(nt, old->ent[i].fn), old->ent[i].fn, old->ent[i].id);
            fn_cnt++;
        }
    __atomic_store_n(&fn_cur, nt, __ATOMIC_RELEASE);
}


/* Record that the named function fn has interface id (ground truth). */
void tzd_fn_reg(const void *fn, unsigned long id)
{
    fn_ent *e;
    if (!fn)
        return;
    /* No signal handler of the program starts on a thread that is in
       here (hold.c, task #130).  */
    tzd_lk_take(TZD_LK_FN);
    if (!fn_cur || (fn_cnt + 1) * 4 >= fn_cur->cap * 3)    /* keep load < 0.75 */
        fn_grow();
    e = fn_slot(fn_cur, fn);
    if (!e->fn) {
        fn_put(e, fn, id);
        fn_cnt++;
    }
    else if (e->id != id)
        tzd_trap("libc2d: a function is registered under two interfaces "
                 "(task #61)\n");
    tzd_lk_drop(TZD_LK_FN);
}

/* At __tzd_fncast(T, fn): fn must have been registered with id(T). */
void tzd_fn_check(const void *fn, unsigned long id)
{
    fn_table *t;
    if (!fn)
        return;                    /* a null function pointer is not confusion */
    t = __atomic_load_n(&fn_cur, __ATOMIC_ACQUIRE);
    if (t) {
        fn_ent *e = fn_slot(t, fn);
        if (__atomic_load_n(&e->fn, __ATOMIC_ACQUIRE) == fn) {
            if (e->id == id)
                return;
            tzd_trap("libc2d: function pointer interface mismatch "
                     "(task #61)\n");
        }
    }
    tzd_trap("libc2d: function pointer not registered for this interface "
             "(task #61)\n");
}

/* Static dispatch tables: each unit's tzd_fninit section lists {fn, 0, id}
   to register at startup (a tzd_fn_reg call is not a constant, task #61).
   Same 24-byte record layout as tzd_shinit; zero (padding) entries are
   skipped, exactly as tzd_sh_init_static does.  */
struct tzd_fn_init { const void *fn; const void *pad; unsigned long id; };
extern const struct tzd_fn_init __start_tzd_fninit[] __attribute__((weak));
extern const struct tzd_fn_init __stop_tzd_fninit[] __attribute__((weak));

void tzd_fn_init_static(void)
{
    const struct tzd_fn_init *t = __start_tzd_fninit;
    if (!t)
        return;
    for (; t < __stop_tzd_fninit; t++)
        if (t->fn)
            tzd_fn_reg(t->fn, t->id);
}
