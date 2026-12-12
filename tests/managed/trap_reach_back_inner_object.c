/* The address was formed from a pointer to an inner object: the cast
   back gives that inner object's bounds, not the enclosing allocation's
   (task #119, #127).  */
// @tzd member=derived.base group=g writer=open_it,close_it reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; long more; };
struct outer { long before; struct derived d; long after; };

static struct base *open_it(void)
{
    struct outer *o = malloc(sizeof *o);
    struct derived *d = &o->d;
    d->extra = 5;
    return &d->base;
}

static void close_it(struct base *b)
{
    struct derived *d = (struct derived *) b;
    long *p = (long *) d;
    d->more = 1;
    p[-1] = 7;
}

int main(void)
{
    close_it(open_it());
    return 0;
}
