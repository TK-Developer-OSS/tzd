/* printf, malloc, argv through libd only (no host libc).  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
  char *p = malloc(32);
  strcpy(p, "libd");
  printf("hello from %s, argc=%d last=%s\n", p, argc, argv[argc - 1]);
  free(p);
  return 0;
}
