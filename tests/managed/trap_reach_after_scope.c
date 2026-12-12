/* A reach ends with its memory: a later object at the same stack address
   has no open reach, also in a writer of the group (task #119).  */
// @tzd member=ctx.total group=g writer=open_it,use_it reach=through:hash
#include <string.h>
struct ctx { long total[2]; long hash[4]; };
struct plain { long a[2]; long b[4]; };

__attribute__((noinline)) static void open_it(void)
{
    struct ctx c;
    memset(c.total, 0, sizeof c.total + sizeof c.hash);
}
__attribute__((noinline)) static void use_it(void)
{
    struct plain o;             /* where c was */
    long *q = o.a;
    memset(&o, 0, sizeof o);
    q[2] = 1;                   /* past o.a: no reach here */
}
int main(void)
{
    open_it();
    use_it();
    return 0;
}
