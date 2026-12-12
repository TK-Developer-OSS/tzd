/* read(2) into 8 bytes asking for 64: the system call is not made.  */
#include <unistd.h>
#include <fcntl.h>
int main(void) { char b[8]; int fd = open("/dev/zero", O_RDONLY); read(fd, b, 64); return 0; }
