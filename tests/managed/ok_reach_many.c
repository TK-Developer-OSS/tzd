/* The ledger grows with its use: more members open at one time than its
   first size (task #122).  */
// @tzd member=rec.tag group=g writer=main reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };
#define N 40000
static char *open[N];

int main(void)
{
    int bad = 0;
    for (int i = 0; i < N; i++) {
        struct rec *r = malloc(sizeof *r);
        open[i] = r->tag;
    }
    for (int i = 0; i < N; i++) {
        open[i][15] = (char) i;
        bad += open[i][15] != (char) i;
    }
    return bad;
}
