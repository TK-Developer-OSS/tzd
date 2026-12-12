/* The annotated member reaches its parent, not further.  */
struct hdr { int len; int type; };
int main(void)
{
    struct {
        // @tzd group=g writer=main reach=end
        struct hdr n;
        char buf[32];
    } req;
    char keep[8];
    struct hdr *h = &req.n;
    ((char *) h)[sizeof req] = 1;
    return keep[0];
}
