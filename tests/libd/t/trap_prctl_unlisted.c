/* An operation libd has no rule for stops (fail-stop), as an unlisted
   ioctl request does.  */
#include <sys/prctl.h>
int main(void)
{
  return prctl(PR_SET_MM, PR_SET_MM_ARG_START, 0, 0, 0);
}
