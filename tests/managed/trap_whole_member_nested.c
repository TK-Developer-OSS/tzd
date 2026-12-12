/* member_reach ... end gives the member the rest of its struct.  When the parent
   is itself a member of a declared object, that is the parent member,
   not the object around it.  */
// @tzd member=in.a group=g writer=main reach=end
struct in { char a[4]; char b[4]; };
struct outer { int x; struct in i; char keep[8]; };
struct outer o;
int main(void)
{
    char *p = o.i.a;
    p[5] = 1;                 /* o.i.b: named by the annotation */
    p[8] = 2;                 /* o.keep */
    return 0;
}
