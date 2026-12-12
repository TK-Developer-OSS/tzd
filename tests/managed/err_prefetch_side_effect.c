/* A __builtin_prefetch operand is not evaluated, so one with a side
   effect is refused.  */
int main(void)
{
  int a[4] = { 0 }, i = 0;
  __builtin_prefetch(&a[i++]);
  return a[i];
}
