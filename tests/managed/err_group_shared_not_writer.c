/* A variable that names only its group has the group's writers: a
   function not among them cannot store into it.  */
// @tzd group=cfg writer=load
static int a;
// @tzd group=cfg
static int b;
static void load(void) { a = 1; b = 1; }
int main(void) { load(); b = 2; return a + b; }
