/* Names are unique: `fillers` is a group name given to a function, so a
   function whose own name is `fillers` and that was not given the group
   name is an error -- the list would name it too (task #120).  */
// @tzd member=rec.tag group=g writer=fillers reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

// @tzd group=fillers
static char *open_tag(struct rec *r) { return r->tag; }

static void fillers(char *p)
{
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fillers(open_tag(r));
    return 0;
}
