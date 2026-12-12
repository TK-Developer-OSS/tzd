/* The same callback recovered with __tzd_fncast is checked and called.  */
typedef void (*cb_t)(int, const void *, unsigned long, void *);
static int got;
static void my_cb(int w, const void *b, unsigned long n, void *arg)
{ got = w + (int) n + ((const char *) b)[0] + *(int *) arg; }
static cb_t keep;
static void set(void (*fp)(void)) { keep = __tzd_fncast(cb_t, fp); }
int main(void)
{
  int a = 1;
  set((void (*)(void)) my_cb);
  keep(2, "x", 3, &a);
  return got == 2 + 3 + 'x' + 1 ? 0 : 1;
}
