/* task #82 (-ftzd-strpart): what string parts leave alone.  Writes inside
   a part and reads past its end (the upper bound stays the block's end),
   differences against the block, a part at the start of the block, and a
   char pointer that does not follow a NUL (it may step back).
   tzd-flags: -ftzd-strpart */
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

static char *mid(char *s)
{
    return s + 3;                   /* inside a string: not a part start */
}

int main(void)
{
    char *a, *b, *c, *m;
    arena = top = malloc(64);
    a = put("first");
    b = put("second");
    c = put("third");
    b[0] = 'S';                     /* inside the part */
    if (b[7] != 't')                /* past its end: the next part */
        return 1;
    if (b - arena != 6 || c - b != 7)
        return 2;
    a[-0] = 'F';                    /* the first part is the block start */
    m = mid(b);
    if (m[-1] != 'c')               /* steps back inside the string */
        return 3;
    free(arena);
    return 0;
}
