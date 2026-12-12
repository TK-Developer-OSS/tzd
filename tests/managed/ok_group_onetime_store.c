/* A write group with a onetime function: it writes the group's memory
   by name and through a pointer while a writer calls it
   (task #79, #121).  */
// @tzd group=counter writer=bump onetime=add
static int count[2];

static void add(int *p, int n) { *p += n; count[1] += n; }

static void bump(void) { add(&count[0], 2); }

int main(void)
{
    bump();
    return count[0] == 2 && count[1] == 2 ? 0 : 1;
}
