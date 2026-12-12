/* libc2d: write groups (task #79, spec 5/6; user space first).

   A static object declared with `// @tzd group=G writer=N1,N2` lives in
   section tzd_grp; cc1tzd lists it in section tzd_grpd as
   {address, group, size}.  Every store through a pointer whose address
   falls in tzd_grp calls tzd_grp_store with the record of the function
   that writes: a function that does not hold the object's group
   (names.c) traps.  The
   section and its descriptor table are fixed at link time: there is
   nothing to initialize, so no write before main is unchecked.  */
#include <d/pointer.h>
#include "sys.h"

struct tzd_grp_desc {
    const char *addr;
    const char *gid;         /* the group: the address of its name */
    tzd_size_t size;
};

/* Keeps section tzd_grp (and so __start_tzd_grp / __stop_tzd_grp, which
   every unit's checks refer to) present in every program.  Never written:
   it has no descriptor, a store into it traps.  */
__attribute__((section("tzd_grp"), used, aligned(16)))
char tzd_grp_anchor[16];

extern const struct tzd_grp_desc __start_tzd_grpd[] __attribute__((weak));
extern const struct tzd_grp_desc __stop_tzd_grpd[] __attribute__((weak));

static void puts0(const char *s)
{
    tzd_size_t n = 0;
    while (s[n])
        n++;
    tzd_sys_write(2, tzd_ptr_make((void *) s, n), n);
}

void tzd_grp_store(const void *addr, const struct tzd_who *who)
{
    const char *a = (const char *) addr;
    const struct tzd_grp_desc *d;
    for (d = __start_tzd_grpd; d < __stop_tzd_grpd; d++) {
        if (!d->addr || a < d->addr || a - d->addr >= (long) d->size)
            continue;
        if (tzd_holds(d->gid, who))
            return;
        puts0("tzd: write to memory of group ");
        puts0(d->gid);
        tzd_holds_explain(d->gid, who);
        tzd_sys_exit(134);
    }
    puts0("tzd: write into the group section outside any grouped object by ");
    puts0(who && who->name ? who->name : "a function");
    puts0("\n");
    tzd_sys_exit(134);
}
