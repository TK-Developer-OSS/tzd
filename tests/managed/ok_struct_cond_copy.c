/* A struct with a pointer member assigned from c ? a : b (SQLite's Lemon
   parser, task #92): the chosen arm's pointer keeps its bounds.  */
#include <stdio.h>
#include <string.h>
struct tok { const char *z; int n; };
int main (void)
{
  char a[4] = "abc", b[8] = "defghij";
  struct tok x = { a, 3 }, y = { b, 7 }, r[2];
  for (int i = 0; i < 2; i++)
    r[i] = (i == 0 ? x : y);
  if (strlen (r[0].z) != 3 || strlen (r[1].z) != 7)
    return 1;
  if (r[1].z[6] != 'j')
    return 2;
  return 0;
}
