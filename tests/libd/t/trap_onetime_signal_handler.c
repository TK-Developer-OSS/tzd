/* A signal handler that runs in the middle of a writer is not called by
   the writer: a onetime function called in the handler holds nothing
   (task #121).  */
// @tzd member=rec.name group=g writer=fill onetime=memcpy reach=alloc
#include <signal.h>
#include <stdlib.h>
#include <string.h>
struct rec { int n; char name[4]; };
static char *held;

static void on_signal(int sig)
{
    (void) sig;
    memcpy(held, "0123456789", 11);
}

static void fill(struct rec *r)
{
    held = r->name;
    memcpy(held, "abcdef", 7);
    raise(SIGUSR1);
}

int main(void)
{
    struct rec *r = malloc(sizeof *r + 28);
    signal(SIGUSR1, on_signal);
    fill(r);
    free(r);
    return 0;
}
