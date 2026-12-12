/* A bounds error inside a thread stops the program (task #83 step 4).  */
#include <pthread.h>
#include <stdlib.h>

static void *run(void *p)
{
  char *b = malloc(16);
  int i;
  for (i = 0; i <= 16; i++)
    b[i] = (char) i;                    /* b[16] traps */
  return p;
}

int main(void)
{
  pthread_t t;
  pthread_create(&t, 0, run, 0);
  pthread_join(t, 0);
  return 0;
}
