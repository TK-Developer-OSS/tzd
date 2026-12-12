/* task #142: `// @tzd variable=NAME group=G ...` gives a variable its
   group from another place (a header, for sources that are compiled as
   they are).  The writer writes; the function named in onetime= writes
   when the writer calls it.  */
// @tzd variable=level group=config writer=load_config onetime=set_int
// @tzd variable=limit group=config
static int level;
static int limit = 10;

static void set_int(int *p, int v) { *p = v; }

static void load_config(void)
{
    level = 2;
    set_int(&limit, 20);
}

int main(void)
{
    load_config();
    return level == 2 && limit == 20 ? 0 : 1;
}
