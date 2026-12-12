/* __builtin_prefetch is a hint: its operand is not evaluated, so naming
   the element one past the end makes no access (OpenSSL hashtable).  */
#include <stdio.h>
struct ent { long hash; void *value; };
struct nb { struct ent entries[4]; };
int main(void)
{
  struct nb n[2] = { 0 };
  long sum = 0;
  for (int i = 0; i < 2; i++) {
    __builtin_prefetch(n[i + 1].entries);     /* one past the end on the last turn */
    __builtin_prefetch(&n[i + 1]);
    sum += n[i].entries[0].hash;
  }
  printf("prefetch %ld\n", sum);
  return 0;
}
