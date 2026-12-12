/* A socket filter that claims more instructions than its array has.  */
#include <sys/socket.h>
struct filt { unsigned short code; unsigned char jt, jf; unsigned k; };
struct prog { unsigned short len; struct filt *filter; };
int main(void)
{
  int s = socket(AF_INET, SOCK_STREAM, 0);
  struct filt all[1] = { { 0x06, 0, 0, 0xffff } };
  struct prog p = { 32, all };
  return setsockopt(s, SOL_SOCKET, SO_ATTACH_FILTER, &p, sizeof p);
}
