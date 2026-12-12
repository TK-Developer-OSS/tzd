/* Atomic arithmetic on a pointer slot is refused (task #83): only load,
   store, exchange and compare-exchange go through the bounds table.  */
static char a[16];
static char *slot = a;
int main (void)
{
  char *p = __atomic_fetch_add (&slot, 1, __ATOMIC_SEQ_CST);
  return p == a;
}
