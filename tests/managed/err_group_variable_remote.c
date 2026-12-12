/* task #142: a store that names a variable given its group by
   `// @tzd variable=`, in a function the group does not name, is a
   compile error (as with the annotation right before the variable).  */
// @tzd variable=level group=config writer=load_config
static int level;

static void load_config(void) { level = 2; }

int main(void)
{
    load_config();
    level = 3;
    return 0;
}
