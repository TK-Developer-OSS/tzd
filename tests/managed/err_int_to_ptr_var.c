/* A computed integer made a typed pointer stays an error.  */
#include <stdint.h>
struct reg { int v; };
int main(int argc, char **argv)
{
  struct reg *r = (struct reg *) (intptr_t) argc;
  return r != 0;
}
