/* A signal comes while its thread is inside a table of the runtime: here
   the ledger of open members, during the wipe of a large local.  The
   handler starts when the thread is out of the table -- its own wipes
   and checks need the same table (task #130: bash's SIGCHLD handler
   waited for its own thread for ever).  */
// @tzd member=rec.name group=g writer=fill onetime=memcpy reach=alloc
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
struct rec { int n; char name[4]; };
static volatile unsigned long ticks;
static struct rec *kept;

static void on_tick(int sig)
{
    char buf[64];               /* wiped when the handler ends */
    char *p = malloc(24);       /* the allocator is a table too */
    buf[sig & 63] = 1;
    ticks += buf[sig & 63];
    free(p);
}

static unsigned long work(int i)
{
    char big[300000];           /* its wipe looks through the whole ledger */
    char *q = malloc(40);
    unsigned long r;
    big[i % sizeof big] = (char) i;
    r = big[i % sizeof big] + (q != 0);
    free(q);
    return r;
}

static void fill(struct rec *r)
{
    char *p = r->name;          /* open from here on: the ledger is in use */
    memcpy(p, "abcdefghijkl", 13);
}

int main(void)
{
    struct itimerval it = { { 0, 300 }, { 0, 300 } };
    struct sigaction sa, old;
    time_t t0 = time(0);
    unsigned long sum = 0;
    int i;
    kept = malloc(sizeof *kept + 28);
    fill(kept);
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_tick;
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGALRM, &sa, 0) != 0)
        return 2;
    /* The program is told its own handler back.  */
    if (sigaction(SIGALRM, 0, &old) != 0 || old.sa_handler != on_tick
        || old.sa_flags != SA_RESTART)
        return 3;
    setitimer(ITIMER_REAL, &it, 0);
    for (i = 0; ticks < 2000 && time(0) - t0 < 20; i++)
        sum += work(i);
    memset(&it, 0, sizeof it);
    setitimer(ITIMER_REAL, &it, 0);
    signal(SIGALRM, SIG_DFL);
    free(kept);
    return ticks >= 2000 && sum ? 0 : 4;
}
