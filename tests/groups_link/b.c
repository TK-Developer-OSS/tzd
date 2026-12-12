// @tzd group=cfg writer=cfg-load,cfg-patch
static int b;
// @tzd group=cfg-patch
static void patch(void) { b = 2; }
int other(void) { patch(); return b; }
