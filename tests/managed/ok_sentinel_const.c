/* A small constant as a typed pointer is a sentinel: a value to compare
   (gnulib's local_tz, SQLite's (sqlite3_mutex *) 8).  It can be stored,
   loaded and passed; it reaches no bytes.  */
#include <stdio.h>
struct zone { int off; };
#define LOCAL ((struct zone *) 1)
#define NOOP ((struct zone *) 8)
struct holder { struct zone *z; };
static int kind(struct zone *z)
{
  return z == 0 ? 0 : z == LOCAL ? 1 : z == NOOP ? 8 : 100 + z->off;
}
int main(void)
{
  struct zone real = { 5 };
  struct holder h = { LOCAL };
  struct zone *volatile v = NOOP;
  if (kind(h.z) != 1 || kind(v) != 8 || kind(&real) != 105 || kind(0)) return 1;
  h.z = &real;
  printf("sentinel %d\n", kind(h.z));
  return 0;
}
