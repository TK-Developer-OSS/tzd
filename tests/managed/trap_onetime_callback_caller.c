/* qsort is called by a function that does not hold the group; its
   comparison function is a writer and calls a library function.  What
   qsort does after the comparison returns is still done for the
   function that called qsort (task #121: the record of who called is
   per call, not one place that the last call overwrites).  */
// @tzd member=rec.keys group=g writer=open_keys,cmp onetime=qsort,memcmp reach=end
#include <stdlib.h>
#include <string.h>
struct rec { int keys[1]; int more[7]; };
static int *kept;

static int *open_keys(struct rec *r) { return kept = r->keys; }

static int cmp(const void *a, const void *b)
{
    return memcmp(a, b, sizeof(int));
}

static void sort_them(void) { qsort(kept, 8, sizeof(int), cmp); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    int *k = open_keys(r);
    k[0] = 3;
    for (int i = 0; i < 7; i++)
        r->more[i] = 7 - i;
    sort_them();
    return 0;
}
