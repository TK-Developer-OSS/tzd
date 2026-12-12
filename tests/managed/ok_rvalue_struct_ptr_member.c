/* A pointer member of a struct rvalue (a call's result, as libcrux's
   as_ref (ct).ptr in OpenSSH): loaded from the temporary's slot with its
   bounds, not 8 bytes read as a whole value record (task #83).  */
#include <string.h>
typedef struct { void *ptr; unsigned long len; } S;
typedef struct { unsigned char value[64]; } CT;
__attribute__((noinline)) static S as_ref (CT *self)
{
  return (S) { .ptr = self->value, .len = sizeof self->value };
}
int main (void)
{
  static CT ct;
  unsigned char to[96];
  char x[4] = "abc", y[4] = "xyz";
  S a = { x, 3 }, b = { y, 3 };
  memset (ct.value, 5, sizeof ct.value);
  memcpy (to + 32, as_ref (&ct).ptr, as_ref (&ct).len);
  return to[40] == 5 && ((char *) (1 ? a : b).ptr)[1] == 'b' ? 0 : 1;
}
