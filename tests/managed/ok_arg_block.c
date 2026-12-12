/* The argument block as one object: a title written over the argv
   strings and the environment strings behind them, as setproctitle
   implementations do.  */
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

  if (len <= (long) strlen(start)) return 1;   /* more than argv[0] */
  memset(start, 0, len + 1);
  memcpy(start, "title", len < 5 ? len : 5);
  printf("block %s\n", len > 0 ? "ok" : "empty");
  return 0;
}
