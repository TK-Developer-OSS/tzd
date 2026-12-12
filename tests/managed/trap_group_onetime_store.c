/* The same onetime function, called by a function outside the group:
   the write stops (task #79, #121).  */
// @tzd group=counter writer=bump onetime=add
static int count[2];

static void add(int n) { count[1] += n; }

static void bump(void) { add(2); }

static void other(void) { add(2); }

int main(void)
{
    bump();
    other();
    return 0;
}
