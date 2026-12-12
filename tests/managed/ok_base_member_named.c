/* C-style inheritance: the base struct is the first member and code
   casts &d->base back to the derived type.  The annotation names it
   (task #116).  */
// @tzd member=derived.base group=g writer=main,get reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; };

static int get(struct base *b) { return ((struct derived *) b)->extra; }

int main(void)
{
    struct derived *d = malloc(sizeof *d);
    d->extra = 5;
    return get(&d->base) == 5 ? 0 : 1;
}
