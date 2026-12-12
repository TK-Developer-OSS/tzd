/* Each level is listed: the permission passes from the writer to put,
   and from put to deeper, each for its one call (task #121).  */
// @tzd member=rec.tag group=g writer=fill onetime=put,deeper reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

static void deeper(char *p, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = 'a';
}

static int id(int n) { return n; }

/* A call among the arguments does not take the place of the call.  */
static void put(char *p, int n) { deeper(p, id(n)); }

static void fill(struct rec *r) { put(r->tag, id(16)); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return r->rest[11] == 'a' ? 0 : 1;
}
