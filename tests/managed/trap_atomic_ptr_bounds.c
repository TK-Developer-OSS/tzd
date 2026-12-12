/* A pointer read with __atomic_load_n has the bounds it was stored with:
   one past them traps (task #83; before, the load read a value record
   from memory, base and size from the bytes after the slot).  */
static char a[16];
static char *slot;
int main (void)
{
  __atomic_store_n (&slot, a, __ATOMIC_RELEASE);
  char *p = __atomic_load_n (&slot, __ATOMIC_ACQUIRE);
  return p[16];                                /* traps */
}
