/* musl's a_cas_p on a pointer slot (dcngettext's bindings list): under
   libd it goes through the bounds table (tzd_sh_cas), so the list it
   publishes is loaded with its bounds.  */
#include <libintl.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
  const char *d = bindtextdomain("foo", "/usr/share/locale");
  const char *e = bindtextdomain("bar", "/tmp");
  const char *f = bindtextdomain("foo", 0);
  printf("%s %s %s\n", d, e, f);
  return strcmp(f, "/usr/share/locale") != 0 || strcmp(e, "/tmp") != 0;
}
