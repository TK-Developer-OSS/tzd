/* Members of one group share its writers: the first names them, the
   others name only the group (pragma and comment form).  */
// @tzd member=ctx.total group=hashctx writer=fill,main onetime=memset reach=through:hash
// @tzd member=ctx2.total group=hashctx reach=through:hash
#include <string.h>
struct ctx { int wbuf[4]; long total[2]; long hash[4]; int after; };
struct ctx2 { long total[2]; long hash[2]; int after; };
struct box {
    // @tzd group=hashctx reach=end
    int head[2];
    int tail[2];
};
static void fill(struct ctx2 *c) { memset(c->total, 1, sizeof c->total + sizeof c->hash); }
int main(void)
{
    struct ctx c; struct ctx2 c2; struct box b;
    c.after = 5; c2.after = 6;
    memset(c.total, 0, sizeof c.total + sizeof c.hash);
    fill(&c2);
    memset(b.head, 0, sizeof b);
    return c.after == 5 && c2.after == 6 && b.tail[1] == 0 ? 0 : 1;
}
