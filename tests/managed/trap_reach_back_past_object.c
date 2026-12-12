/* The cast back in a writer gives the bounds of the pointer the member's
   address was formed from, no more: an access past that object is still
   checked and stops (task #119, #127).  */
// @tzd member=derived.base group=g writer=open_it,close_it reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; long more; };

static struct base *open_it(void)
{
    struct derived *d = malloc(sizeof *d);
    d->extra = 5;
    return &d->base;
}

static void close_it(struct base *b)
{
    struct derived *d = (struct derived *) b;
    d[1].more = 1;
    free(d);
}

int main(void)
{
    close_it(open_it());
    return 0;
}
