/* The most members open at one time is a limit of the program
   (tzd_reach_limit; `tzd --reach-limit=N` at link time).  Past it the
   program stops (task #122).  */
// @tzd member=rec.tag group=g writer=main reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };
unsigned long tzd_reach_limit = 4;
static char *open[8];

int main(void)
{
    for (int i = 0; i < 8; i++) {
        struct rec *r = malloc(sizeof *r);
        open[i] = r->tag;
    }
    return 0;
}
