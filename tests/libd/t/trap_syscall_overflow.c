/* syscall(SYS_getrandom) into 8 bytes asking for 64: the pointer keeps
   its bounds through syscall(2), the system call is not made.  */
#include <unistd.h>
#include <sys/syscall.h>
int main(void) { char b[8]; syscall(SYS_getrandom, b, 64, 0); return 0; }
