/* A pointer taken through an integer and back inside one expression
   keeps its bounds: aligning (busybox pwd_grp), tag bits in the low
   bits (urcu rculfhash).  */
#pragma tzd pointer_via_integer
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
struct node { struct node *next; long v; };
static struct node *set_flag(struct node *n) { return (struct node *) ((uintptr_t) n | 1); }
static struct node *clear_flag(struct node *n) { return (struct node *) ((uintptr_t) n & ~(uintptr_t) 3); }
static int flagged(struct node *n) { return (uintptr_t) n & 1; }
int main(void)
{
  char *buf = malloc(64);
  char **members = (char **) (((intptr_t) (buf + 3) + sizeof members[0])
                              & -(intptr_t) sizeof members[0]);
  struct node a = { 0, 42 }, *t;
  members[0] = buf;
  members[1] = 0;
  t = set_flag(&a);
  if (!flagged(t) || flagged(&a)) return 1;
  printf("%ld %d\n", clear_flag(t)->v, members[0] == buf);
  return clear_flag(t)->v != 42;
}
