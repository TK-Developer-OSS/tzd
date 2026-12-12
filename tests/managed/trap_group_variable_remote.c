/* task #142: a variable given its group by `// @tzd variable=`, written
   through a pointer by a function the group does not name: stops.  */
// @tzd variable=level group=config writer=load_config
static int level;

static void load_config(void) { level = 2; }

static void bump(int *p) { *p += 1; }

int main(void)
{
    load_config();
    bump(&level);
    return 0;
}
