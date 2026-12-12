/* The expected value of a compare-exchange passed as void *: it converts
   to the type of the first argument, as in C (APR apr_atomic_casptr).  */
#pragma tzd atomics
#include <stdio.h>
static void *casptr(volatile void **mem, void *ptr, const void *cmp)
{
  __atomic_compare_exchange_n(mem, (void *)&cmp, ptr, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  return (void *)cmp;
}
int main(void)
{
  static int a, b;
  void *slot = &a;
  void *old = casptr((volatile void **)&slot, &b, &a);
  if (old != &a || slot != &b) return 1;
  old = casptr((volatile void **)&slot, &a, &a);     /* fails: slot is &b */
  if (old != &b || slot != &b) return 2;
  *(int *)slot = 7;
  printf("cas %d\n", b);
  return b != 7;
}
