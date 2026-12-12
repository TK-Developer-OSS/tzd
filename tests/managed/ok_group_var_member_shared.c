/* One group, one list of writers: the first annotation names them, a
   member and a second variable of the same group share them.  */
#include <string.h>
// @tzd group=cfg writer=load onetime=memset
static int cfg_gen;
struct rec {
    int n;
    // @tzd group=cfg reach=end
    int head[2];
    int tail[2];
};
// @tzd group=cfg
static struct rec cfg;

static void load(void)
{
    memset(cfg.head, 0, sizeof cfg.head + sizeof cfg.tail);
    cfg.n = 1;
    cfg_gen = 2;
}
int main(void)
{
    load();
    return cfg.n == 1 && cfg_gen == 2 && cfg.tail[1] == 0 ? 0 : 1;
}
