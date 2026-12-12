// @tzd group=cfg writer=load
static int b;
static void load(void) { b = 2; }
int other(void) { load(); return b; }
