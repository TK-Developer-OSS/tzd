/* libc2d: member reach at run time (task #116, #119, #120, #121).

   A member annotated `// @tzd group=G writer=G1,G2 reach=LIMIT` keeps its
   own bounds in every pointer.  When a function that holds the group
   forms the member's address, cc1tzd calls tzd_reach_open: the ledger
   then says that the member at that address may be passed, up to WIDE
   bytes from its start, by the holders of G.  Nothing else changes: an
   access past the member fails its bounds check as always, and the
   failure comes here (tzd_bounds_fail).  It is let through only when
   the pointer is the member's (same base, same size), the access is
   inside the declared reach, and the function doing it holds the group
   (names.c: a writer, or a onetime function called by a holder) --
   wherever the pointer went in between.

   Going back to the enclosing object: the code casts the member's
   address back to the type it came from (a base struct as the first
   member; an allocator's header before the object).  The ledger keeps
   the bounds of the pointer the address was formed from, and an explicit
   cast to another pointer type in a holder of the group gives a pointer
   with those bounds again (tzd_reach_back).  What that function then
   passes on is the enclosing object's pointer, as it was before the
   member was taken.

   An entry ends with its memory: the wipe at scope exit and at free, and
   the unmapping of a region, remove it (tzd_reach_purge).

   The ledger grows with its use, up to tzd_reach_limit entries at one
   time (163840; a program is linked with another limit by
   `tzd --reach-limit=N`).  Past the limit the program stops.

   Groups across translation units: every unit lists its groups in
   section tzd_grps ("G:G1,G2;G3").  One group has one list of writers
   and one of onetime names in the whole program; tzd_grp_check stops
   the program at start-up otherwise (bin/tzd checks the same at link
   time).  */
#include <d/pointer.h>
#include "sys.h"
#include "hold.h"

struct reach {
    const char *addr;       /* 0: free, 1: removed */
    tzd_size_t msize;       /* the member's own size */
    tzd_size_t wide;        /* its reach from addr */
    const char *ob;         /* bounds of the pointer it was formed from */
    tzd_size_t os;
    const char *gid;        /* the group: the address of its name */
};

#define RBITS0 15
#define GONE ((const char *) 1)

/* The most entries at one time.  Weak: `tzd --reach-limit=N` links a
   program with its own.  */
__attribute__((weak)) unsigned long tzd_reach_limit = 163840;

static struct reach *tab;
static unsigned rbits = RBITS0;
#define RN (1ul << rbits)
static unsigned long filled;        /* live + removed */
unsigned long tzd_reach_n;          /* live */
/* Not zero once the program may have an open reach or a write group
   (from the start of main when it has groups, else from the first
   tzd_reach_open; never cleared): the functions named by a group then
   say whom they call (tzd_grant_set) and take who called them
   (tzd_grant_take).  Not earlier: the thread pointer must be set.  */
unsigned long tzd_reach_on;

/* The ledger's lock.  No signal handler of the program starts on a
   thread that has it (hold.c): a handler's own wipes come here too.  */
static void lock(void)
{
    tzd_lk_take(TZD_LK_REACH);
}

static void unlock(void)
{
    tzd_lk_drop(TZD_LK_REACH);
}

static unsigned long slot_of(const char *a)
{
    return (((unsigned long) a >> 6) * 0x9E3779B97F4A7C15ul) >> (64 - rbits);
}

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

static struct reach *find(const char *addr, tzd_size_t msize)
{
    unsigned long i, k;
    if (!tab)
        return 0;
    for (i = slot_of(addr), k = 0; k < RN; i = (i + 1) & (RN - 1), k++) {
        if (!tab[i].addr)
            return 0;
        if (tab[i].addr == addr && tab[i].msize == msize)
            return &tab[i];
    }
    return 0;
}

/* Drop the removed entries, in a table sized for the live ones (called
   with the table half full).  */
static void rebuild(void)
{
    struct reach *old = tab, *nw;
    unsigned long i, j, on = RN;
    unsigned nb = RBITS0;
    while ((1ul << nb) < tzd_reach_n * 4 && nb < 40)
        nb++;
    nw = tzd_sys_mmap_noreserve((1ul << nb) * sizeof *nw);
    if (!nw)
        tzd_trap("tzd: no memory for the reach ledger\n");
    rbits = nb;
    for (i = 0; i < on; i++) {
        if (!old[i].addr || old[i].addr == GONE)
            continue;
        for (j = slot_of(old[i].addr); nw[j].addr; j = (j + 1) & (RN - 1))
            ;
        nw[j] = old[i];
    }
    tab = nw;
    filled = tzd_reach_n;
    tzd_sys_munmap(old, on * sizeof *old);
}

void tzd_reach_open(const void *addr, tzd_size_t msize, tzd_size_t wide,
                    const void *ob, tzd_size_t os,
                    const char *gid, const struct tzd_who *who)
{
    struct reach *e;
    unsigned long i;
    const char *ca = addr, *cob = ob;
    if (!addr)
        return;
    /* Not known, or not around the member: the member's reach.  */
    if (!cob || ca < cob || (tzd_size_t) (ca - cob) > os
        || os - (tzd_size_t) (ca - cob) < msize)
        cob = ca, os = wide < msize ? msize : wide;
    if (wide <= msize && cob == ca && os <= msize)
        return;                 /* nothing past the member */
    __atomic_store_n(&tzd_reach_on, 1, __ATOMIC_RELEASE);
    /* Only a holder of the group opens the member (a onetime function
       forms the address like anyone when no holder called it).  */
    if (!tzd_holds(gid, who))
        return;
    lock();
    if (!tab) {
        tab = tzd_sys_mmap_noreserve(RN * sizeof *tab);
        if (!tab)
            tzd_trap("tzd: no memory for the reach ledger\n");
    }
    e = find(addr, msize);
    if (e) {
        e->wide = wide;
        e->ob = cob;
        e->os = os;
        e->gid = gid;
        unlock();
        return;
    }
    if (tzd_reach_n >= tzd_reach_limit)
        tzd_trap("tzd: too many members with an open reach at one time "
                 "(the limit is set at link time: tzd --reach-limit=N)\n");
    if (filled >= RN / 2)
        rebuild();
    for (i = slot_of(addr); tab[i].addr; i = (i + 1) & (RN - 1))
        ;
    tab[i].addr = addr;
    tab[i].msize = msize;
    tab[i].wide = wide;
    tab[i].ob = cob;
    tab[i].os = os;
    tab[i].gid = gid;
    filled++;
    __atomic_store_n(&tzd_reach_n, tzd_reach_n + 1, __ATOMIC_RELEASE);
    unlock();
}

/* The memory [p, p+n) ends: no entry of a member in it stays.  */
void tzd_reach_purge(const void *p, tzd_size_t n)
{
    const char *lo = p, *hi = lo + n;
    unsigned long g, i, k, gone = 0;
    if (!__atomic_load_n(&tzd_reach_n, __ATOMIC_ACQUIRE) || !n)
        return;
    lock();
    if (!tab || !tzd_reach_n) {
        unlock();
        return;
    }
    if ((n >> 6) >= RN / 8) {
        for (i = 0; i < RN; i++)
            if (tab[i].addr >= lo && tab[i].addr < hi
                && tab[i].addr != GONE) {
                tab[i].addr = GONE;
                gone++;
            }
    } else {
        for (g = (unsigned long) lo >> 6; g <= ((unsigned long) hi - 1) >> 6;
             g++) {
            i = slot_of((const char *) (g << 6));
            for (k = 0; k < RN && tab[i].addr; i = (i + 1) & (RN - 1), k++)
                if (tab[i].addr != GONE && tab[i].addr >= lo
                    && tab[i].addr < hi) {
                    tab[i].addr = GONE;
                    gone++;
                }
        }
    }
    if (gone)
        __atomic_store_n(&tzd_reach_n, tzd_reach_n - gone,
                         __ATOMIC_RELEASE);
    unlock();
}

/* A bounds check of N bytes at A against [B, B+S) failed in WHO (null:
   hand-written runtime code, which acts for no one).  Returns only when
   the access is inside a member's open reach and WHO holds its group.  */
void tzd_bounds_fail(const char *msg, const void *a, const void *b,
                     tzd_size_t s, tzd_size_t n, const struct tzd_who *who)
{
    struct reach e, *p;
    const char *ca = a, *cb = b;
    tzd_size_t off;
    if (!b || !__atomic_load_n(&tzd_reach_n, __ATOMIC_ACQUIRE))
        tzd_trap_bounds(msg, a, b, s, n);
    lock();
    p = find(cb, s);
    if (p)
        e = *p;
    unlock();
    if (!p)
        tzd_trap_bounds(msg, a, b, s, n);
    off = (tzd_size_t) (ca - cb);
    if (ca < cb || off > e.wide || n > e.wide - off) {
        /* Outside the reach too.  When the function does not hold the
           group, say so: its cast back to the object around the member
           gave it the member's bounds only.  */
        if (!tzd_holds(e.gid, who)) {
            puts0(msg);
            puts0("tzd: access outside a member with a declared reach (a "
                  "cast back to the object around it is for the group)");
            tzd_holds_explain(e.gid, who);
            msg = "";
        }
        tzd_trap_bounds(msg, a, b, s, n);
    }
    if (n && tzd_hp_live(b) == 0)
        tzd_trap_bounds("tzd: use of freed heap memory\n", a, b, s, n);
    if (tzd_holds(e.gid, who))
        return;
    puts0(msg);
    puts0("tzd: access past a member with a declared reach");
    tzd_holds_explain(e.gid, who);
    tzd_trap_bounds("", a, b, s, n);
}

/* An explicit cast, in WHO, of a pointer at A with bounds [B, B+S) to
   another pointer type.  When the pointer is a member's with an open
   reach and WHO holds its group, the result has the bounds of the
   pointer the member's address was formed from; else its own.  The
   address is given back as it came: the pointer after the cast is one
   value, this function's result.  */
struct tzd_abs tzd_reach_back(const void *a, const void *b, tzd_size_t s,
                              const struct tzd_who *who)
{
    struct tzd_abs r;
    struct reach e, *p;
    r.a = (void *) a;
    r.b = (void *) b;
    r.s = s;
    if (!b || !__atomic_load_n(&tzd_reach_n, __ATOMIC_ACQUIRE))
        return r;
    lock();
    p = find(b, s);
    if (p)
        e = *p;
    unlock();
    if (!p || !tzd_holds(e.gid, who) || tzd_hp_live(b) == 0)
        return r;
    r.b = (void *) e.ob;
    r.s = e.os;
    return r;
}

/* ---- one list of names per group in the whole program ---- */

/* Called right before the program's main.  */
void tzd_reach_start(void);

extern const char __start_tzd_grps[] __attribute__((weak));
extern const char __stop_tzd_grps[] __attribute__((weak));

static int same_group(const char *x, const char *y)
{
    while (*x && *x != ':' && *x == *y)
        x++, y++;
    return (*x == ':' || !*x) && (*y == ':' || !*y);
}

static int same_text(const char *x, const char *y)
{
    while (*x && *x == *y)
        x++, y++;
    return *x == *y;
}

void tzd_grp_check(void)
{
    const char *x, *y, *end = __stop_tzd_grps;
    if (!__start_tzd_grps)
        return;
    for (x = __start_tzd_grps; x < end; ) {
        if (!*x) {
            x++;
            continue;
        }
        for (y = x; *y; y++)
            ;
        for (y++; y < end; ) {
            if (!*y) {
                y++;
                continue;
            }
            if (same_group(x, y) && !same_text(x, y)) {
                puts0("tzd: a group has different lists of names in "
                      "different translation units: ");
                puts0(x);
                puts0(" and ");
                puts0(y);
                puts0("\n");
                tzd_sys_exit(134);
            }
            while (*y)
                y++;
        }
        while (*x)
            x++;
    }
    tzd_names_check();
}

void tzd_reach_start(void)
{
    if ((unsigned long) __start_tzd_grps < (unsigned long) __stop_tzd_grps)
        __atomic_store_n(&tzd_reach_on, 1, __ATOMIC_RELEASE);
}
