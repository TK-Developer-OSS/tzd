/* One group has one list of writers, on variables too.  */
// @tzd group=cfg writer=load
static int a;
// @tzd group=cfg writer=other
static int b;
int main(void) { return a + b; }
