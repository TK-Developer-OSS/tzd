/* The bounds table under threads (task #83 step 4): each thread stores and
   loads pointers in its own slots, but the slots of all threads share
   lock stripes (32 KiB apart), so the stripe locks are contended all
   the time.  Every load must come back with the bounds of the object
   the thread stored (no torn entry, no false trap, no deadlock).  */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

enum { T = 4, ROUNDS = 200000, STRIDE = 32768 / sizeof(char *) };
static char **slots;                    /* T slots, one stripe */
static char small[T][8], big[T][4096];
static long ids[T];

static void *run(void *p)
{
  long k = *(long *) p;
  char **s = &slots[k * STRIDE];
  long i, sum = 0;
  for (i = 0; i < ROUNDS; i++) {
    char *v = (i & 1) ? big[k] : small[k];
    *s = v;                             /* store: entry under the lock */
    char *r = *s;                       /* load: consistent snapshot */
    if (r != v) return (void *) 0;
    sum += r[(i & 1) ? 4095 : 7];       /* in bounds of what was stored */
  }
  return sum == 0 ? &small[k][0] : 0;
}

int main(void)
{
  pthread_t t[T];
  long k;
  slots = calloc(T * STRIDE, sizeof *slots);
  for (k = 0; k < T; k++) {
    ids[k] = k;
    if (pthread_create(&t[k], 0, run, &ids[k])) return 1;
  }
  for (k = 0; k < T; k++) {
    void *r;
    pthread_join(t[k], &r);
    if (r != &small[k][0]) return 2;
  }
  puts("stripes ok");
  return 0;
}
