/* The element copied from a struct value keeps the bounds of its
   pointer: an access past them traps.  */
typedef struct { char *ptr; unsigned long len; } S;
int main (void)
{
  char x[4] = "abc";
  S d = { x, 3 };
  S b[1] = { d };
  return b[0].ptr[4];
}
