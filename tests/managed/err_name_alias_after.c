/* The names of a function are fixed when its body starts: an alias that
   a list names comes before the function (task #120).  */
// @tzd group=cfg writer=set_mode
static int mode;
void set_mode_impl(int m) { (void) m; }
extern __typeof(set_mode_impl) set_mode __attribute__((alias("set_mode_impl")));

int main(void)
{
    set_mode(3);
    return mode;
}
