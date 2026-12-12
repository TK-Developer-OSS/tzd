/* Directories: create, list, remove.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
int main(void)
{
  char d[] = "/tmp/libd-dir-XXXXXX", p[64];
  int n = 0;
  if (!mkdtemp(d)) return 1;
  snprintf(p, sizeof p, "%s/file", d);
  close(open(p, O_CREAT | O_WRONLY, 0600));
  DIR *dir = opendir(d);
  struct dirent *e;
  while ((e = readdir(dir))) if (!strcmp(e->d_name, "file")) n++;
  closedir(dir);
  struct stat st;
  if (stat(p, &st) || !S_ISREG(st.st_mode)) return 2;
  unlink(p); rmdir(d);
  printf("dir ok %d\n", n);
  return n != 1;
}
