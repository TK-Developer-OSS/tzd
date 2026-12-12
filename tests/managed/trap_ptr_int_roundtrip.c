/* The pointer made back from the integer has the bounds of the pointer
   it came from: moving it out of the object and using it stops.  */
#pragma tzd pointer_via_integer
#include <stdint.h>
#include <stdlib.h>
int main(void)
{
  char *buf = malloc(16);
  long *volatile p = (long *) (((intptr_t) buf + 64) & -8);
  return (int) *p;
}
