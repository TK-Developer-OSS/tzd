/* libd's functions hold a group only when the list names them, for the
   call made by a holder (task #121).  The functions that do the work
   below a public function carry its name: onetime=strcat covers the
   strcpy and strlen inside it, onetime=snprintf the formatting below
   it.  */
// @tzd member=rec.name group=g writer=fill onetime=strcat,snprintf,strlen,memcpy,strtol,qsort reach=alloc
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct rec { int n; char name[4]; };

static int cmp(const void *a, const void *b)
{
    return *(const char *) a - *(const char *) b;
}

static int fill(struct rec *r)
{
    char *p = r->name;
    char out[32];
    memcpy(p, "ab", 3);
    strcat(p, "cdefgh");
    snprintf(p + 8, 8, "%d", 4321);
    if (strlen(p) != 12)
        return 1;
    if (strtol(p + 8, 0, 10) != 4321)
        return 2;
    qsort(p, 12, 1, cmp);
    snprintf(out, sizeof out, "%s", p);
    return strcmp(out, "1234abcdefgh") != 0;
}

int main(void)
{
    struct rec *r = malloc(sizeof *r + 28);
    int rc = fill(r);
    free(r);
    return rc;
}
