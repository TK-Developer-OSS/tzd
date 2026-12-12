/* A sentinel reaches no bytes: reading through it stops.  */
struct zone { int off; };
int main(void)
{
  struct zone *volatile z = (struct zone *) 8;
  return z->off;
}
