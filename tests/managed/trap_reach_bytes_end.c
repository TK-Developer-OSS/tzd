/* `bytes 5` is five bytes from the start of def: the sixth is outside.  */
// @tzd member=db.def group=g writer=main reach=bytes:5
struct db { char def[4]; char off[4]; int n; };
int main(void)
{
    struct db d = { { 'a', 'b', 'c', 'd' }, { 1, 1, 1, 1 }, 9 };
    const char *p = d.def;
    return p[5];
}
