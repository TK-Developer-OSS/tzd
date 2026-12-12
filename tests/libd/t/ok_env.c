/* The environment from the initial stack, and changes to it.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void)
{
  const char *h = getenv("PATH");
  if (!h) return 1;
  if (setenv("LIBD_X", "one", 1) || strcmp(getenv("LIBD_X"), "one")) return 2;
  if (unsetenv("LIBD_X") || getenv("LIBD_X")) return 3;
  printf("env ok\n");
  return 0;
}
