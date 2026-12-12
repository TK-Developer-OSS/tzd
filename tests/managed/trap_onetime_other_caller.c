/* A onetime function called by a function that does not hold the group
   has no permission: the pointer alone is not enough (task #121).  */
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };
static char *kept;

static void put(char *p, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = 'a';
}

static void fill(struct rec *r) { kept = r->tag; put(r->tag, 16); }

static void other(void) { put(kept, 16); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    other();
    return 0;
}
