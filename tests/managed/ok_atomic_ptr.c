/* Atomic builtins on pointer slots (task #83): load, store, exchange and
   compare-exchange (the _n forms and the generic ones) keep the bounds of
   the pointer stored; OpenSSL's RCU publishes pointers this way.  */
#include <stdlib.h>
static char a[16], b[64];
static char *slot = a;

int main (void)
{
  char *p = __atomic_load_n (&slot, __ATOMIC_ACQUIRE);
  if (p != a) return 1;
  p[15] = 1;                                   /* a's bounds */
  __atomic_store_n (&slot, b, __ATOMIC_RELEASE);
  p = __atomic_load_n (&slot, __ATOMIC_SEQ_CST);
  p[63] = 2;                                   /* b's bounds */
  char *old = __atomic_exchange_n (&slot, a, __ATOMIC_ACQ_REL);
  if (old != b || old[63] != 2) return 2;
  char *exp = b;                               /* wrong guess */
  if (__atomic_compare_exchange_n (&slot, &exp, b, 0, __ATOMIC_SEQ_CST,
				   __ATOMIC_SEQ_CST))
    return 3;
  if (exp != a || exp[15] != 1) return 4;      /* got a, with a's bounds */
  if (!__atomic_compare_exchange_n (&slot, &exp, b, 0, __ATOMIC_SEQ_CST,
				    __ATOMIC_SEQ_CST))
    return 5;
  char *r, *v = a;
  __atomic_load (&slot, &r, __ATOMIC_ACQUIRE);
  if (r != b || r[63] != 2) return 6;
  __atomic_store (&slot, &v, __ATOMIC_RELEASE);
  __atomic_exchange (&slot, &r, &old, __ATOMIC_ACQ_REL);
  if (old != a || slot != b) return 7;
  char **heap = malloc (sizeof *heap);
  __atomic_store_n (heap, a, __ATOMIC_RELEASE);
  if (__atomic_load_n (heap, __ATOMIC_ACQUIRE)[15] != 1) return 8;
  free (heap);
  return 0;
}
