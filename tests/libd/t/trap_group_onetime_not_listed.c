/* A function of libd that the list does not name holds nothing: strcat
   past the member stops, also when a writer calls it (task #121).  */
// @tzd member=rec.name group=g writer=fill onetime=memcpy reach=alloc
#include <stdlib.h>
#include <string.h>
struct rec { int n; char name[4]; };

static void fill(struct rec *r)
{
    char *p = r->name;
    memcpy(p, "ab", 3);
    strcat(p, "cdefgh");
}

int main(void)
{
    struct rec *r = malloc(sizeof *r + 28);
    fill(r);
    free(r);
    return 0;
}
