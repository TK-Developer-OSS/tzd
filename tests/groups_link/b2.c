// @tzd group=cfg writer=cfg-load
static int b;
// @tzd group=cfg-load
static void load(void) { b = 2; }
int other(void) { load(); return b; }
