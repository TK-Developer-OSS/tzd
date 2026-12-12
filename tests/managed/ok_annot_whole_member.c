/* `// @tzd reach=end` right before a member: its address keeps the
   parent's bounds.  Written at the member, it also names a member of a
   struct or union that has no name (task #116).  */
#include <stdlib.h>
struct hdr { int len; int type; };
struct sa4 { short fam; char data[14]; };
struct sa6 { short fam; char data[26]; };

int main(void)
{
    struct {
        // @tzd group=g writer=main reach=end
        struct hdr n;
        char buf[32];
    } req;
    union {
        // @tzd group=g writer=main reach=end
        struct sa4 sa;
        struct sa6 sin6;
    } u;
    struct hdr *h = &req.n;
    ((char *) h)[sizeof(struct hdr) + 31] = 1;       /* req.buf[31] */
    struct sa4 *s = &u.sa;
    ((char *) s)[27] = 2;                            /* u.sin6.data[25] */

    struct blk {
        int n;
        /* @tzd group=g writer=main reach=alloc */
        char data[1];
    } *b = malloc(sizeof(struct blk) + 8);
    b->data[8] = 3;
    return req.buf[31] == 1 && u.sin6.data[25] == 2 && b->data[8] == 3 ? 0 : 1;
}
