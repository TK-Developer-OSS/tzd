/* The parent's bounds still hold: past the structure it stops.  */
// @tzd member=ctx.total group=g writer=main reach=end
struct ctx { unsigned long total[2]; unsigned long hash[4]; };
int main(void)
{
  struct ctx c;
  unsigned long *volatile tp = c.total;
  tp[6] = 1;
  return 0;
}
