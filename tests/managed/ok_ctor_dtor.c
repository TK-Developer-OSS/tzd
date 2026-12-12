/* constructor/destructor (task #26, TK 2026-12-05): called after TzD's
   runtime set-up and at exit while it is still whole.  The constructor
   reads a pointer from a static initializer (its bounds are registered by
   the set-up: before it, the read would trap) and builds a heap string
   that main uses; the destructor prints at exit.  Priorities order the
   constructors as in C.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const source = "ctor-ok";
static char *greeting;
static int order[3], n;

static void __attribute__((constructor (101))) first (void)
{
  order[n++] = 1;
}

static void __attribute__((constructor)) make_greeting (void)
{
  order[n++] = 2;
  greeting = malloc (strlen (source) + 1);
  strcpy (greeting, source);
}

static void __attribute__((destructor)) bye (void)
{
  /* stdout is still open: exit runs the destructors before closing it.  */
  printf ("dtor %s\n", greeting);
}

int main (void)
{
  if (n != 2 || order[0] != 1 || order[1] != 2)
    return 1;
  if (strcmp (greeting, "ctor-ok") != 0)
    return 2;
  printf ("%s\n", greeting);
  return 0;
}
