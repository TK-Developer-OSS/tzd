/* Members of unnamed types are named by their way in: through a named
   type, or from a variable of a function.  The source has no annotation
   of its own.  */
// @tzd member=lsa.u.sa group=g writer=main onetime=memset reach=end
// @tzd member=main:req.n group=g reach=end
#include <string.h>
typedef struct lsa { int len; union { short sa; long sin6[2]; } u; } lsa;
int main(void)
{
    lsa a;
    struct { int n; int ifa; char buf[8]; } req;
    memset(&a.u.sa, 0, sizeof a.u);
    memset(&req.n, 0, sizeof req);
    return a.u.sin6[1] == 0 && req.buf[7] == 0 ? 0 : 1;
}
