/* A filter program that claims more instructions than its array has.  */
#include <sys/prctl.h>
struct filt { unsigned short code; unsigned char jt, jf; unsigned k; };
struct prog { unsigned short len; struct filt *filter; };
int main(void)
{
  struct filt allow[1] = { { 0x06, 0, 0, 0x7fff0000 } };
  struct prog p = { 64, allow };
  prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
  return prctl(PR_SET_SECCOMP, 2, &p);
}
