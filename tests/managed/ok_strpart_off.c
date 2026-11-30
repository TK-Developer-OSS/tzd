/* task #82: without -ftzd-strpart a pointer into an arena has the bounds
   of the whole block, so a write before the string it came from is not
   seen (the gap of tests/vulnpat 26).  */
#include <stdlib.h>
#include <string.h>

static char *arena, *top;

static char *put(const char *s)
{
    char *p = top;
    size_t n = strlen(s) + 1;
    memcpy(p, s, n);
    top += n;
    return p;
}

int main(void)
{
    char *a, *b;
    arena = top = malloc(64);
    a = put("SCRIPT=/index.php");
    b = put("");
    b[-4] = 0;                      /* inside the block: not seen */
    return a[14] == 0 ? 0 : 1;
}
