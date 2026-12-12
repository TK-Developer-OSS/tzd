/* A header struct as the last member, followed by data in the same
   allocation: the annotation names it.  */
// @tzd member=list.h group=g writer=main onetime=memcpy reach=alloc
#include <stdlib.h>
#include <string.h>
struct hdr { int len; int type; };
struct list { struct list *next; struct hdr h; };

int main(void)
{
    char msg[24] = { 0 };
    struct list *l = malloc(sizeof(*l) + 16);
    memcpy(&l->h, msg, sizeof msg);
    char *body = (char *) &l->h + sizeof(struct hdr);
    body[15] = 3;
    return body[15] == 3 ? 0 : 1;
}
