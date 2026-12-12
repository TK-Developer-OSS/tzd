/* An alias of a function is one more name of that function: the list
   names the function by it (task #120).  */
// @tzd group=cfg writer=set_mode
static int mode;
void set_mode_impl(int m);
extern __typeof(set_mode_impl) set_mode __attribute__((alias("set_mode_impl")));
void set_mode_impl(int m) { mode = m; }

int main(void)
{
    set_mode(3);
    return mode - 3;
}
