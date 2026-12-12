/* The ledger's entry ends with the memory: after free, the cast gives
   nothing back (task #119).  */
// @tzd member=derived.base group=g writer=main reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; };

int main(void)
{
    struct derived *d = malloc(sizeof *d);
    struct base *b = &d->base;
    free(d);
    return ((struct derived *) b)->extra;
}
