/* Without the annotation, &d->base has the bounds of the base member
   only: reading the derived part through it traps
   (task #116).  */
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
