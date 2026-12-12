/* A level libd has no rules for stops (fail-stop).  */
#include <sys/socket.h>
int main(void)
{
  int s = socket(AF_INET, SOCK_STREAM, 0), v = 0;
  return setsockopt(s, 283 /* SOL_XDP */, 1, &v, sizeof v);
}
