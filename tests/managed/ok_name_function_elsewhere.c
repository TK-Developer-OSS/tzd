/* `// @tzd function=F group=N` gives a group name to a function away
   from its definition, for sources compiled as they are; names may hold
   '-' (task #120).  */
// @tzd function=fill group=writer-01
// @tzd member=rec.tag group=g writer=writer-01 reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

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
