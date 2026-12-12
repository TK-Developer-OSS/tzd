/* The list names the group `fillers`; a function that was not given
   that name does not go past the member (task #120).  */
// @tzd member=rec.tag group=g writer=fillers reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

// @tzd group=fillers
static char *open_tag(struct rec *r) { return r->tag; }

static void fill(char *p)
{
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(open_tag(r));
    return 0;
}
