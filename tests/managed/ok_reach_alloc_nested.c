/* A [1] tail array inside nested members, saved by one function and
   restored by another (bash unwind_prot.c): each level names its reach
   to the allocation; the restoring writer gets the allocation from the
   ledger (task #119).  */
// @tzd member=SAVED_VAR.desired_setting group=g writer=save,restore,run onetime=memcpy reach=alloc
// @tzd member=uwp.sv group=g reach=alloc
// @tzd member=uwp.sv.v group=g reach=alloc
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
typedef struct { char *variable; int size; char desired_setting[1]; } SAVED_VAR;
struct uwp_head { void *next; void (*cleanup)(void *); };
typedef union uwp {
  struct uwp_head head;
  struct { struct uwp_head uwp_head; void *v; } arg;
  struct { struct uwp_head uwp_head; SAVED_VAR v; } sv;
} UNWIND_ELT;
static UNWIND_ELT *list;
static void restore(void *arg) { SAVED_VAR *sv = arg; memcpy(sv->variable, sv->desired_setting, sv->size); }
static void save(void *var, int size)
{
  size_t allocated = size + offsetof (UNWIND_ELT, sv.v.desired_setting[0]);
  UNWIND_ELT *elt;
  if (allocated < sizeof (UNWIND_ELT)) allocated = sizeof (UNWIND_ELT);
  elt = (UNWIND_ELT *)malloc (allocated);
  elt->head.next = list; elt->head.cleanup = restore;
  elt->sv.v.variable = var; elt->sv.v.size = size;
  memcpy (elt->sv.v.desired_setting, var, size);
  list = elt;
}
static void run(void) { while (list) { UNWIND_ELT *e = list; list = e->head.next; restore(&e->sv.v); free(e); } }
int a; char big[200];
int main(void)
{
  save(&a, sizeof a); save(big, sizeof big);
  a = 5; big[3] = 1;
  run();
  return a + big[3];
}
