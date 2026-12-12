/* qsort called by a writer, with the comparison function listed: every
   level is named, each for its call (task #121).  */
// @tzd member=rec.keys group=g writer=sort_them onetime=qsort,cmp reach=end
#include <stdlib.h>
struct rec { int keys[1]; int more[7]; };

static int cmp(const void *a, const void *b)
{
    return *(const int *) a - *(const int *) b;
}

static void sort_them(struct rec *r) { qsort(r->keys, 8, sizeof(int), cmp); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    r->keys[0] = 9;
    for (int i = 0; i < 7; i++)
        r->more[i] = 7 - i;
    sort_them(r);
    return r->keys[0] == 1 && r->more[6] == 9 ? 0 : 1;
}
