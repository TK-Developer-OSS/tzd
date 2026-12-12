/* A signal handler runs in the middle of a writer.  What the handler's
   own calls say about who calls whom ends with the handler: the writer's
   next call to a onetime function still has the writer behind it
   (task #121).  */
// @tzd member=rec.name group=g writer=fill onetime=memcpy,memcmp reach=alloc
// @tzd member=log.text group=h writer=on_signal onetime=memcpy reach=alloc
#include <signal.h>
#include <stdlib.h>
#include <string.h>
struct rec { int n; char name[4]; };
struct log { int n; char text[4]; };
static struct log *lg;
static volatile int seen;

static void on_signal(int sig)
{
    char *t = lg->text;
    memcpy(t, "signal!", 8);
    seen = sig;
}

static int fill(struct rec *r)
{
    char *p = r->name;
    memcpy(p, "abcdef", 7);
    raise(SIGUSR1);
    memcpy(p + 6, "ghijkl", 7);
    return memcmp(p, "abcdefghijkl", 13) != 0;
}

int main(void)
{
    struct rec *r = malloc(sizeof *r + 28);
    int rc;
    lg = malloc(sizeof *lg + 28);
    signal(SIGUSR1, on_signal);
    rc = fill(r);
    if (!seen || memcmp(lg->text, "sig", 3) != 0)
        rc |= 2;
    free(r);
    free(lg);
    return rc;
}
