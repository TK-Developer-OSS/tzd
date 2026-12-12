/* Offsets kept in pointer-typed members until the buffer has its final
   place (gnulib readutmp): with the pragma the cast carries an integer;
   the pointer is made again from the buffer's base.  */
#pragma tzd integer_in_pointer
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
struct ent { char *name; };
int main(void)
{
  char *buf = malloc(8);
  struct ent e[2];
  strcpy(buf, "ab"); strcpy(buf + 3, "cd");
  e[0].name = (char *) (intptr_t) 0;
  e[1].name = (char *) (intptr_t) (buf + 3 - buf);
  buf = realloc(buf, 64);
  for (int i = 0; i < 2; i++)
    e[i].name = buf + (intptr_t) e[i].name;
  printf("%s %s\n", e[0].name, e[1].name);
  return strcmp(e[1].name, "cd") != 0;
}
