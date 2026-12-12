/* memset is not listed: called by the writer, it still does not go
   past the member (task #121).  */
// @tzd member=rec.tag group=g writer=fill reach=end
#include <stdlib.h>
#include <string.h>
struct rec { char tag[4]; char rest[12]; };

static void fill(struct rec *r) { memset(r->tag, 'a', 16); }

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return 0;
}
