/* Socket options by (level, name): plain values, and a BPF program
   (struct sock_fprog) whose pointer the kernel follows.  */
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
struct filt { unsigned short code; unsigned char jt, jf; unsigned k; };
struct prog { unsigned short len; struct filt *filter; };
int main(void)
{
  int s = socket(AF_INET, SOCK_STREAM, 0), one = 1, v = 0;
  int u = socket(AF_INET, SOCK_DGRAM, 0);
  socklen_t n = sizeof v;
  struct filt all[1] = { { 0x06, 0, 0, 0xffff } };   /* RET 65535 */
  struct prog p = { 1, all };
  if (s < 0 || u < 0) return 1;
  if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one)) return 2;
  if (getsockopt(s, SOL_SOCKET, SO_REUSEADDR, &v, &n) || v != 1) return 3;
  if (setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one)) return 4;
  if (setsockopt(u, SOL_SOCKET, SO_ATTACH_FILTER, &p, sizeof p)) return 5;
  printf("sockopt ok\n");
  return 0;
}
