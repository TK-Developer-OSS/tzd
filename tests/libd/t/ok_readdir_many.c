/* readdir over many entries: records near the end of DIR's buffer are
   shorter than struct dirent; d_name is still a whole char[256].  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
int main(void)
{
  char d[] = "/tmp/libd-rd-XXXXXX", p[96];
  int i, n = 0;
  if (!mkdtemp(d)) return 1;
  for (i = 0; i < 300; i++) {
    snprintf(p, sizeof p, "%s/f%d", d, i);
    close(open(p, O_CREAT | O_WRONLY, 0600));
  }
  DIR *dir = opendir(d);
  struct dirent *e;
  while ((e = readdir(dir))) {
    char name[256];
    memcpy(name, e->d_name, sizeof name);   /* the whole array */
    if (name[0] == 'f') n++;
  }
  closedir(dir);
  for (i = 0; i < 300; i++) { snprintf(p, sizeof p, "%s/f%d", d, i); unlink(p); }
  rmdir(d);
  printf("%d\n", n);
  return n != 300;
}
