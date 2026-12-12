/* %s of an array without a terminator: libd's printf stops at its end.  */
#include <stdio.h>
int main(void) { char s[4] = { 'a', 'b', 'c', 'd' }; printf("%s\n", s); return 0; }
