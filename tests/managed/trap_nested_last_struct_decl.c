/* A struct as the last member of a member: &o.l.tail keeps the bounds
   of o.l, not of the whole of o.  */
struct w { unsigned v; };
struct last { int a; struct w tail; };
struct outer { int x; struct last l; char keep[8]; };
struct outer o;
int main(void)
{
    struct w *q = &o.l.tail;
    q[0].v = 1;
    q[1].v = 2;               /* o.keep */
    return 0;
}
