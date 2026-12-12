/* libd's strcpy stops at the end of the destination block.  */
#include <stdlib.h>
#include <string.h>
int main(void) { char *p = malloc(8); strcpy(p, "0123456789"); return 0; }
