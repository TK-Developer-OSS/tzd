/* A last member declared [1] is a one-element array unless
   `#pragma tzd member_reach` names it (task #116): the second element
   is out of bounds.  */
#include <stdlib.h>
struct blk {
    int n;
    char data[1];
};

int main(void)
{
    struct blk *b = malloc(sizeof(struct blk) + 16);
    b->n = 2;
    b->data[0] = 'a';
    b->data[1] = 'b';
    return b->data[1] == 'b' ? 0 : 1;
}
