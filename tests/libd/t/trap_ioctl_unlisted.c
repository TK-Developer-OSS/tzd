/* An old-style ioctl request libd has no rule for stops with its number.  */
#include <sys/ioctl.h>
int main(void)
{
  return ioctl(0, 0x7777, 0);
}
