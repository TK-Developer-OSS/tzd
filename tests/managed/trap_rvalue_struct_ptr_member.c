/* The pointer taken from a call's struct result keeps its bounds: a copy
   past them traps.  */
#include <string.h>
typedef struct { void *ptr; unsigned long len; } S;
static char small[8];
__attribute__((noinline)) static S get (void) { return (S) { small, 8 }; }
int main (void)
{
  char big[64];
  memcpy (big, get ().ptr, sizeof big);
  return big[0];
}
