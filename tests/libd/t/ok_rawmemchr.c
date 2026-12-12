/* rawmemchr in libd (gnulib then does not bring its word-at-a-time one).  */
#define _GNU_SOURCE
#include <string.h>
#include <stdio.h>
int main(void)
{
  char buf[19] = "x,y,z\n1,2,3\n4,5,6\n";
  char *p = rawmemchr(buf + 12, '\n');
  printf("at %d\n", (int) (p - buf));
  return p != buf + 17;
}
