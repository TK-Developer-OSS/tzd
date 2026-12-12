#include "hdr/../hdr/put.h"
// @tzd group=hd writer=put
static int b;
int other(void) { put(&b, 2); return b; }
