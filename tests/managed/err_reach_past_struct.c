/* A fixed reach cannot run past the end of its struct.  */
// @tzd member=db.def group=g writer=main reach=bytes:64
struct db { char def[4]; char off[4]; int n; };
int main(void) { struct db d = { { 0 }, { 0 }, 0 }; return d.def[0]; }
