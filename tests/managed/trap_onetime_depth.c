/* The permission reaches the function named in onetime= and no
   further: what that function calls must be listed too (task #121).  */
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end
#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

static void deeper(char *p, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = 'a';
}

static void put(char *p, int n) { deeper(p, n); }

static void fill(struct rec *r) { put(r->tag, 16); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return 0;
}
