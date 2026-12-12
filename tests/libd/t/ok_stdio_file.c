/* FILE streams on a real file: write, seek, read back, line input.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void)
{
  char path[] = "/tmp/libd-test-XXXXXX", line[64], buf[8];
  int fd = mkstemp(path);
  FILE *f = fdopen(fd, "w+");
  if (!f) return 1;
  fprintf(f, "alpha %d\nbeta %s\n", 1, "two");
  fseek(f, 0, SEEK_SET);
  if (!fgets(line, sizeof line, f) || strcmp(line, "alpha 1\n")) return 2;
  if (fread(buf, 1, 4, f) != 4 || memcmp(buf, "beta", 4)) return 3;
  fclose(f);
  remove(path);
  printf("stdio ok\n");
  return 0;
}
