/* Heap buffers filled by the kernel (getcwd, read) count as written.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
int main(void)
{
  char *c = malloc(256), *b = malloc(64);
  if (!getcwd(c, 256) || c[0] != '/') return 1;
  int fd = open("/proc/self/stat", O_RDONLY);
  ssize_t n = read(fd, b, 63);
  close(fd);
  if (n <= 0) return 2;
  printf("%c %c\n", c[0], b[0]);
  free(c); free(b);
  return 0;
}
