/* task #79 spec 7: a function taking a pointer, cast to a type that passes
   an int there (bash's INVALID_SIGNAL_HANDLER: wait_for_background_pids
   cast to a signal handler, used as a marker).  The thunk turns the int
   into a pointer that reaches no bytes; that is not a real address in
   the program's source, so it compiles outside kernel mode.  */
#include <stddef.h>

struct procstat { int pid; };
typedef void handler(int);

static int count(struct procstat *ps)
{
    return ps ? ps->pid : 0;
}

#define INVALID_HANDLER ((handler *) count)

static handler *old = INVALID_HANDLER;

int main(void)
{
    return old == INVALID_HANDLER ? 0 : 1;
}
