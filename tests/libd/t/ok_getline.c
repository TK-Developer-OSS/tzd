/* getline grows its buffer with realloc.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void)
{
  FILE *f = tmpfile();
  char *line = 0;
  size_t cap = 0;
  int i;
  for (i = 0; i < 300; i++) fputc('a' + i % 26, f);
  fputc('\n', f);
  rewind(f);
  ssize_t n = getline(&line, &cap, f);
  printf("getline %zd\n", n);
  free(line);
  fclose(f);
  return n != 301;
}
