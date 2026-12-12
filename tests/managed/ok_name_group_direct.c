/* A function given the group's own name is a writer of the group: no
   writer= list is needed (task #120).  */
// @tzd member=rec.tag group=rec-tail reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

// @tzd group=rec-tail
static void fill(struct rec *r)
{
    char *p = r->tag;
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return r->rest[11] == 'a' ? 0 : 1;
}
