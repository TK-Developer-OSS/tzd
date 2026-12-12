/* A wrapper struct (its only member is the whole struct) inside a
   declared object: &o.a.v reaches o.a, not o's other members.  */
struct w { unsigned v; };
struct outer { int x; struct w a; char keep[8]; };
struct outer o;
int main(void)
{
    unsigned *p = &o.a.v;
    p[0] = 1;
    p[1] = 2;                 /* o.keep */
    return 0;
}
