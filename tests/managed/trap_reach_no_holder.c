/* A group without a writer= list, whose name was given to no function:
   no one holds it, the member stays a member (task #116, #120).  */
// @tzd member=derived.base group=g reach=end
#include <stdlib.h>
struct base { int id; };
struct derived { struct base base; int extra; };
int main(void)
{
    struct derived *d = malloc(sizeof *d);
    struct base *b = &d->base;
    ((int *) b)[1] = 5;
    return d->extra;
}
