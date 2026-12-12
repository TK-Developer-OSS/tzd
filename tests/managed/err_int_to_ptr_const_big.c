/* A constant beyond the first page is an address, not a sentinel.  */
struct reg { int v; };
int main(void)
{
  struct reg *r = (struct reg *) 0x40001000;
  return r != 0;
}
