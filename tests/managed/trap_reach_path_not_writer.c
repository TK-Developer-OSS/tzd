/* A path names the member; outside the writers it has its own bounds.  */
// @tzd member=fill:req.n group=g writer=other reach=end
#include <string.h>
static void fill(void)
{
    struct { int n; int ifa; char buf[8]; } req;
    memset(&req.n, 0, sizeof req);
}
int main(void) { fill(); return 0; }
