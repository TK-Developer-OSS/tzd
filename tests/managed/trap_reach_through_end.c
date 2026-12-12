/* `through hash` ends at the end of hash: the next member is outside.  */
// @tzd member=ctx.total group=g writer=main reach=through:hash
#include <string.h>
struct ctx { int wbuf[4]; long total[2]; long hash[4]; int after; };
int main(void)
{
    struct ctx c;
    memset(c.total, 0, sizeof c.total + sizeof c.hash + 1);
    return 0;
}
