// @tzd group=cfg writer=cfg-load
static int a;
// @tzd group=cfg-load
static void load(void) { a = 1; }
int other(void);
int main(void) { load(); return a + other() - 3; }
