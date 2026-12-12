/* The keep-parent rules inside a member of a declared object still reach
   the whole of that member.  */
// @tzd member=in.a group=g writer=main reach=end
// @tzd member=mid.b group=g writer=main reach=end
struct base { int id; };
struct mid { struct base b; int extra; };
struct in { char a[4]; char b[4]; };
struct outer { int x; struct mid m; struct in i; char keep[8]; };
struct outer o;
int main(void)
{
    struct mid *m = (struct mid *) &o.m.b;   /* first member: back to mid */
    m->extra = 7;
    char *p = o.i.a;
    p[7] = 1;
    return o.m.extra == 7 && o.i.b[3] == 1 ? 0 : 1;
}
