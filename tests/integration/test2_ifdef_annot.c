/* Integration test 2: an annotation inside a disabled #ifdef branch.
   Found while writing test1.  The annotation is read from the source text
   even when its branch is disabled, so without -DA the build fails ("must
   come right before the declaration").  Code that switches declarations
   with #ifdef (CONFIG_* in the kernel) cannot annotate them.  Whether a
   disabled annotation should be ignored is not decided yet.

   tzd-case: enabled   0    -DA
   tzd-case: disabled  0    gap
*/
#ifdef A
// @tzd group=g1 writer=f
static char x[4];
#else
static char x[4];
#endif

void f(void) { x[0] = 1; }

int main(void)
{
    f();
    return x[0] - 1;
}
