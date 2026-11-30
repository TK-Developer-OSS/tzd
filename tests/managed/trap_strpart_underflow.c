/* task #82 (-ftzd-strpart): strings packed back to back into one malloc'd
   block (an arena, as PHP-FPM keeps its request variables).  A pointer
   computed before the start of the second string writes the end of the
   first: with string parts the returned pointer cannot reach before it.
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

int main(void)
{
    char *a, *b;
    arena = top = malloc(64);
    a = put("SCRIPT=/index.php");
    b = put("");                    /* an empty value */
    b[(int) strlen(b) - 4] = 0;     /* before the string: traps */
    return a[0] == 'S' ? 0 : 1;
}
