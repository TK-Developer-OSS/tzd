/* A list holds names, not functions: `fillers` is a group name given to
   two functions, and the member's group lists it as a writer
   (task #120).  */
// @tzd member=rec.tag group=g writer=fillers reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

// @tzd group=fillers
static void fill_a(struct rec *r)
{
    char *p = r->tag;
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}

// @tzd group=fillers
static int sum(struct rec *r)
{
    const char *p = r->tag;
    int n = 0;
    for (int i = 0; i < 16; i++)
        n += p[i] == 'a';
    return n;
}

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill_a(r);
    return sum(r) == 16 ? 0 : 1;
}
