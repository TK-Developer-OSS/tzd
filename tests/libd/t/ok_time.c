/* Clocks and broken-down time.  */
#include <stdio.h>
#include <string.h>
#include <time.h>
int main(void)
{
  struct timespec ts;
  char buf[64];
  time_t t = 86400 * 365;
  if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 1;
  if (time(0) < 1700000000) return 2;
  strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", gmtime(&t));
  printf("%s\n", buf);
  return strcmp(buf, "1971-01-01 00:00:00") != 0;
}
