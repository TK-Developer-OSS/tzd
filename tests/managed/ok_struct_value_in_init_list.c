/* A struct value as an element of a brace initializer ({ d } for an
   array of structs, a member given a whole struct): its pointer slots
   keep their bounds (OpenSSH's libcrux ML-KEM: Eurydice_slice buf[1] =
   { data }; the copy had no bounds entries, task #83).  */
#include <string.h>
typedef struct { char *ptr; unsigned long len; } S;
struct outer { int tag; S s; };
static int use (S a[1]) { return a[0].ptr[a[0].len - 1]; }
int main (void)
{
  char x[4] = "abc";
  S d = { x, 3 };
  S b[1] = { d };
  struct outer o = { 1, d };
  struct outer p = { .s = d, .tag = 2 };
  S c[2] = { d, { x + 1, 2 } };
  S m[1];
  memcpy (m, b, sizeof m);
  return use (b) == 'c' && o.s.ptr[2] == 'c' && p.s.ptr[0] == 'a'
	 && c[0].ptr[1] == 'b' && c[1].ptr[1] == 'c' && use (m) == 'c' ? 0 : 1;
}
