/* A declared reach applies only in its writer functions: the same
   address formed in another function has the member's own bounds.  */
// @tzd member=derived.base group=g writer=open_it reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; };

static struct base *open_it(struct derived *d) { return &d->base; }
static struct base *other(struct derived *d) { return &d->base; }

int main(void)
{
    struct derived *d = malloc(sizeof *d);
    ((struct derived *) open_it(d))->extra = 1;     /* allowed */
    ((struct derived *) other(d))->extra = 2;       /* traps */
    return 0;
}
