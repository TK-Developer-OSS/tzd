/* After r = (c ? x : y), r.z has the chosen arm's bounds: reading past
   them traps (task #92).  */
struct tok { char *z; int n; };
int main (int argc, char **argv)
{
  (void) argv;
  char a[4] = "abc", b[8] = "defghij";
  struct tok x = { a, 3 }, y = { b, 7 }, r;
  r = (argc > 5 ? y : x);
  volatile char c = r.z[6];	/* x.z is 4 bytes: out of bounds */
  return c;
}
