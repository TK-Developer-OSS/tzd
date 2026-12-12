/* Compiled as a libd unit (the pragma tzd-libd.h puts first).  */
#pragma tzd libd
/* A constructor is called by the start-up with no arguments: on libd it
   must be void (void) (task #26).  */
static void __attribute__((constructor)) init (int *p)
{
  (void) p;
}
int main (void) { return 0; }
