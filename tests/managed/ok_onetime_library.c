/* A library function is a function like any other: memset goes past
   the member when the group lists it as onetime and a holder calls it
   (task #121).  */
// @tzd member=rec.tag group=g writer=fill onetime=memset reach=end
#include <stdlib.h>
#include <string.h>
struct rec { char tag[4]; char rest[12]; };

static void fill(struct rec *r) { memset(r->tag, 'a', 16); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return r->rest[11] == 'a' ? 0 : 1;
}
