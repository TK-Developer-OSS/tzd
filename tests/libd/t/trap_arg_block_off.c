/* Without #pragma tzd arg_block each argument string is its own object:
   the same write stops at the end of argv[0].  */
#include <string.h>
#include <stdio.h>
extern char **environ;
int main(int argc, char **argv)
{
  char *last = 0, *start = argv[0];
  long len;
  int i;
  for (i = 0; i < argc; i++)
    if (!last || last + 1 == argv[i])
      last = argv[i] + strlen(argv[i]);
  for (i = 0; environ[i]; i++)
    if (last + 1 == environ[i])
      last = environ[i] + strlen(environ[i]);
  len = strlen(start) + 8; (void) last;

  memset(start, 0, len);
  return 0;
}
