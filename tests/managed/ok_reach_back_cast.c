/* Going back from a member's address to the enclosing object: an
   explicit cast in a writer of the group gives the bounds of the pointer
   the address was formed from -- here the allocation, with the header
   kept before the object.  What the writer then passes on is the
   object's pointer again: helpers need not be writers (task #119).  */
// @tzd member=derived.base group=g writer=open_it,close_it reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; long more; };

static void clear(struct derived *d) { d->extra = 0; d->more = 0; }

static struct base *open_it(void)
{
    long *h = malloc(sizeof(long) + sizeof(struct derived));
    struct derived *d = (struct derived *) (h + 1);
    h[0] = 42;
    d->extra = 5;
    return &d->base;
}

static long close_it(struct base *b)
{
    struct derived *d = (struct derived *) b;
    long *h = (long *) d;
    long v;
    clear(d);
    h--;
    v = h[0];
    free(h);
    return v;
}

int main(void)
{
    return close_it(open_it()) == 42 ? 0 : 1;
}
