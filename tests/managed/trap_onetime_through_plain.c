/* Between the writer and the onetime function stands a function the
   group does not name: the onetime function was not called by a holder
   (task #121).  */
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

static void put(char *p, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = 'a';
}

static void plain(char *p) { put(p, 16); }

static void fill(struct rec *r) { plain(r->tag); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return 0;
}
