/* An alias of a variable names the same object; it was left an undefined
   reference (task #83).  A strong alias only: a weak one may be replaced
   at link time by a definition of another size (err_weak_object).  */
static int base_v = 7;
extern __typeof(base_v) alias_v __attribute__((__alias__("base_v")));
static int *const ptr_v = 0;
extern __typeof(ptr_v) alias_p __attribute__((__alias__("ptr_v")));
int main(void)
{
  base_v = 9;
  return alias_v == 9 && alias_p == 0 ? 0 : 1;
}
