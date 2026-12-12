/* onetime=: a function that holds the group only while a holder of the
   group calls it.  The writer lends it the member for that one call
   (task #121).  */
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

static void put(char *p, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = 'a';
}

static void fill(struct rec *r) { put(r->tag, 16); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return r->rest[11] == 'a' ? 0 : 1;
}
