/* The list names a function by its own name: one function in the whole
   program has it (task #120).  c2.c has another `load`.  */
// @tzd group=cfg writer=load
static int a;
static void load(void) { a = 1; }
int other(void);
int main(void) { load(); return a + other() - 3; }
