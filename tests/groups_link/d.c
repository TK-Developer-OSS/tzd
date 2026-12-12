/* A function of a header is one function, however a unit spells the
   header's path: d2.c includes the same file as "hdr/../hdr/put.h".  */
#include "hdr/put.h"
// @tzd group=hd writer=put
static int a;
int other(void);
int main(void) { put(&a, 1); return a + other() - 3; }
