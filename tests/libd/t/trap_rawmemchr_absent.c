/* A search for a byte that is not there stops at the end of the object.  */
#define _GNU_SOURCE
#include <string.h>
int main(void)
{
  char buf[4] = "abc";
  return rawmemchr(buf, 'z') != 0;
}
