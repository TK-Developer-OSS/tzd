/* L on an integer conversion means ll, as in glibc (net-tools reads
   /proc/net/dev with %Lu).  */
#include <stdio.h>
#include <string.h>
int main(void)
{
  unsigned long long a = 0, b = 0;
  long long c = 0, n = 0;
  char buf[64];
  if (sscanf("18446744073709551615 42 -7", "%Lu %Lx %Ld", &a, &b, &c) != 3)
    return 1;
  if (a != 18446744073709551615ULL || b != 0x42 || c != -7) return 2;
  snprintf(buf, sizeof buf, "%Lu %LX %Ld%Ln", a, b, c, &n);
  printf("%s %lld\n", buf, n);
  return strcmp(buf, "18446744073709551615 42 -7") != 0 || n != 26;
}
