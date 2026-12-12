/* Number conversions both ways.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void)
{
  char *end, buf[64];
  long l = strtol("  -1234xyz", &end, 10);
  double d = strtod("3.25e2", 0);
  if (l != -1234 || strcmp(end, "xyz")) return 1;
  snprintf(buf, sizeof buf, "%g %.3f %x %5s|", d, 1.0 / 3, 255, "ab");
  printf("%s\n", buf);
  return strcmp(buf, "325 0.333 ff    ab|") != 0;
}
