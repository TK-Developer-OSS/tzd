/* whole_member did not say how far or where: replaced by member_reach.  */
#pragma tzd whole_member derived.base
struct base { int id; };
struct derived { struct base base; int extra; };
int main(void) { struct derived d = { { 0 }, 0 }; return d.extra; }
