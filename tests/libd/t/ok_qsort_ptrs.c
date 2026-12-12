/* qsort moves structures holding pointers: the bounds move with them
   (libc2d's qsort), so the strings are still readable after sorting.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct e { int k; char *name; };
static int cmp(const void *a, const void *b)
{ return ((const struct e *)a)->k - ((const struct e *)b)->k; }
int main(void)
{
  struct e v[5];
  const char *n[5] = { "five", "three", "one", "four", "two" };
  int k[5] = { 5, 3, 1, 4, 2 }, i;
  for (i = 0; i < 5; i++) { v[i].k = k[i]; v[i].name = strdup(n[i]); }
  qsort(v, 5, sizeof *v, cmp);
  for (i = 0; i < 5; i++) printf("%d=%s%c", v[i].k, v[i].name, i < 4 ? ' ' : '\n');
  for (i = 0; i < 5; i++) free(v[i].name);
  return 0;
}
