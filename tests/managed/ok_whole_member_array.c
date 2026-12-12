/* whole_member on an array member: the pointer it decays to reaches the
   members behind it (a context whose counter must be directly before
   its hash words, filled by one loop).  */
// @tzd member=ctx.total group=g writer=main reach=end
#include <stdio.h>
struct ctx { unsigned long total[2]; unsigned long hash[4]; int tail; };
int main(void)
{
  struct ctx c;
  unsigned long *tp = c.total;
  for (int i = 0; i < 2 + 4; i++)
    tp[i] = i;
  printf("%lu\n", c.hash[3]);
  return c.hash[3] != 5;
}
