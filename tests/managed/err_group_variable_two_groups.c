/* task #142: one variable, one group.  */
// @tzd variable=level group=config writer=load_config
// @tzd variable=level group=other writer=load_config
static int level;

static void load_config(void) { level = 2; }

int main(void)
{
    load_config();
    return 0;
}
