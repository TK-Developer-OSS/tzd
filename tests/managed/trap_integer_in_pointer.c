/* A carried integer reaches no bytes, also when it happens to be the
   address of a live object.  */
#pragma tzd integer_in_pointer
#include <stdint.h>
int main(void)
{
  int x = 5;
  intptr_t n = (intptr_t) &x;
  int *volatile p = (int *) n;
  return *p;
}
