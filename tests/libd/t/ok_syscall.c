/* syscall(2) on libd: known numbers work (pointers checked), others are
   ENOSYS rather than unchecked addresses handed to the kernel.  */
#define _GNU_SOURCE
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <sys/syscall.h>

int main(void)
{
  unsigned char b[32] = {0};
  long r = syscall(SYS_getrandom, b, sizeof b, 0);
  if (r != (long) sizeof b) { printf("getrandom %ld\n", r); return 1; }
  if (syscall(SYS_gettid) != gettid()) return 2;
  if (syscall(SYS_getpid) != getpid()) return 3;
  errno = 0;
  if (syscall(SYS_read, 0, b, 1) != -1 || errno != ENOSYS) return 4;
  puts("syscall ok");
  return 0;
}
