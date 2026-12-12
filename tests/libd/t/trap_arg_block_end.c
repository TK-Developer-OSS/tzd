/* With the pragma the block still has an end.  */
#pragma tzd arg_block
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
  len = last - start;

  memset(start, 0, len + 2);
  return 0;
}
