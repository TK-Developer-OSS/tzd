/* The limits of a declared reach: through a later member, a number of
   bytes, the end of the struct.  */
// @tzd member=ctx.total group=g writer=main onetime=memset reach=through:hash
// @tzd member=db.def group=g reach=bytes:5
#include <string.h>
struct ctx { int wbuf[4]; long total[2]; long hash[4]; int after; };
struct db { char def[4]; char off[4]; int n; };

int main(void)
{
    struct ctx c;
    struct db d = { { 'a', 'b', 'c', 'd' }, { 0 }, 9 };
    c.after = 5;
    memset(c.total, 0, sizeof c.total + sizeof c.hash);
    const char *p = d.def;
    int n = 0;
    while (p[n]) n++;                 /* ends on d.off[0] */
    return c.after == 5 && n == 4 && d.n == 9 ? 0 : 1;
}
