#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct hrec { int n; char name[4]; };
static void hfill(struct hrec *r) { memcpy(r->name, "abcdefg", 8); }
int main(void)
{
    struct hrec *r = malloc(sizeof *r + 12);
    hfill(r);
    fputs(r->name, stdout);
    write(1, r->name, 3);
    return 0;
}
