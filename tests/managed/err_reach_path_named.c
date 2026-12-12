/* A path goes through unnamed types only: a named type is annotated by
   its own name.  */
// @tzd member=outer.in.a group=g writer=main reach=end
struct inner { int a; int b; };
struct outer { struct inner in; int c; };
int main(void) { struct outer o = { { 0, 0 }, 0 }; return o.c; }
