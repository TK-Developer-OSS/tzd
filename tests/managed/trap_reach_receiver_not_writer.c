/* The reach follows the member, not the pointer: a function that is not
   a writer of the group cannot go past the member through a pointer a
   writer formed and handed to it (task #119).  */
// @tzd member=derived.base group=g writer=main reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; };

static void set(struct base *b) { ((struct derived *) b)->extra = 7; }

int main(void)
{
    struct derived *d = malloc(sizeof *d);
    d->extra = 5;
    set(&d->base);
    return d->extra;
}
