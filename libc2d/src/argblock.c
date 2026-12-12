/* `#pragma tzd arg_block`: the kernel's argument block as one object.

   The kernel places the argv strings and then the environment strings
   back to back on the initial stack; its own interface treats that run
   as one area (mm->arg_start..env_end, what /proc/PID/cmdline shows).
   By default each string is an object of its own, bounded by its NUL.
   A program that rewrites the area as a whole (setproctitle in sshd,
   and the same code in other daemons) says so with the pragma: every
   string that lies back to back with its neighbour then gets the bounds
   of the whole run.  A string that is not adjacent keeps its own bounds.

   Only linked when a unit carries the pragma (cc1tzd emits a reference
   to tzd_arg_block); the start-up code calls it through a weak
   reference.  */
#include <d/pointer.h>
#include <d/shadow.h>

static tzd_size_t str_size(const char *s)
{
    tzd_size_t n = 0;
    while (s[n])
        n++;
    return n + 1;
}

void tzd_arg_block(char **argv, tzd_size_t argc, char **envp, tzd_size_t envc)
{
    tzd_size_t total = argc + envc, i = 0, j, k;
#define SLOT(n) ((n) < argc ? &argv[n] : &envp[(n) - argc])
    while (i < total) {
        char *start = *SLOT(i), *end;
        if (!start) {
            i++;
            continue;
        }
        end = start + str_size(start);
        for (j = i + 1; j < total && *SLOT(j) == end; j++)
            end += str_size(end);
        if (j - i > 1) {
            tzd_ptr run = tzd_ptr_make(start, (tzd_size_t) (end - start));
            for (k = i; k < j; k++)
                tzd_sh_record(SLOT(k), tzd_ptr_add(run, *SLOT(k) - start));
        }
        i = j;
    }
#undef SLOT
}
