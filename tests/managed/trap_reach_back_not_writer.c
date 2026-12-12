/* The cast back to the enclosing object gives its bounds only in a
   writer of the group: elsewhere the pointer stays the member's
   (task #119).  */
// @tzd member=derived.base group=g writer=open_it reach=end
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
    d->more = 1;
    free(d);
}

int main(void)
{
    close_it(open_it());
    return 0;
}
