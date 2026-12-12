/* prctl by operation: integers, a name in and out, a seccomp filter
   (a struct sock_fprog whose pointer the kernel follows).  */
#include <sys/prctl.h>
#include <stdio.h>
#include <string.h>
struct filt { unsigned short code; unsigned char jt, jf; unsigned k; };
struct prog { unsigned short len; struct filt *filter; };
int main(void)
{
  char name[16];
  int sig = -1;
  struct filt allow[1] = { { 0x06, 0, 0, 0x7fff0000 } };  /* RET ALLOW */
  struct prog p = { 1, allow };
  if (prctl(PR_SET_NAME, "tzd-prctl") || prctl(PR_GET_NAME, name)) return 1;
  if (strcmp(name, "tzd-prctl")) return 2;
  if (prctl(PR_GET_PDEATHSIG, &sig) || sig != 0) return 3;
  if (prctl(PR_SET_DUMPABLE, 0) || prctl(PR_GET_DUMPABLE) != 0) return 4;
  if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) return 5;
  if (prctl(PR_SET_SECCOMP, 2, &p)) return 6;
  if (prctl(PR_GET_SECCOMP) != 2) return 7;
  printf("prctl %s\n", name);
  return 0;
}
