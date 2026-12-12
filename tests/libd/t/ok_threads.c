/* Threads on libd (task #83 step 4): create and join, a mutex around a
   shared counter, pointers handed to a thread and back, thread-local
   variables, a detached thread, C11 thrd_create.  */
#include <pthread.h>
#include <threads.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static long counter;
static __thread int tls_val = 5;

struct job { int id; char *buf; size_t n; };

static void *worker(void *p)
{
  struct job *j = p;
  int i;
  tls_val += j->id;                     /* each thread its own copy */
  for (i = 0; i < 10000; i++) {
    pthread_mutex_lock(&mu);
    counter++;
    pthread_mutex_unlock(&mu);
  }
  snprintf(j->buf, j->n, "job %d tls %d", j->id, tls_val);
  return j->buf;                        /* a pointer back to the joiner */
}

static volatile int detached_done;
static void *detached(void *p)
{
  (void) p;
  detached_done = 1;
  return 0;
}

static int c11_start(void *p)
{
  return *(int *) p * 2;
}

int main(void)
{
  enum { N = 4 };
  pthread_t t[N];
  struct job j[N];
  int i;
  for (i = 0; i < N; i++) {
    j[i].id = i + 1;
    j[i].n = 32;
    j[i].buf = malloc(j[i].n);
    if (pthread_create(&t[i], 0, worker, &j[i])) return 1;
  }
  for (i = 0; i < N; i++) {
    void *r;
    if (pthread_join(t[i], &r)) return 2;
    char want[32];
    snprintf(want, sizeof want, "job %d tls %d", i + 1, 5 + i + 1);
    if (r != j[i].buf || strcmp((char *) r, want)) return 3;
    free(j[i].buf);
  }
  if (counter != N * 10000L) return 4;
  if (tls_val != 5) return 5;           /* main's copy untouched */

  pthread_t d;
  pthread_attr_t a;
  pthread_attr_init(&a);
  pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
  if (pthread_create(&d, &a, detached, 0)) return 6;
  for (i = 0; i < 1000 && !detached_done; i++) usleep(1000);
  if (!detached_done) return 7;

  thrd_t c;
  int v = 21, res = 0;
  if (thrd_create(&c, c11_start, &v) != thrd_success) return 8;
  if (thrd_join(c, &res) != thrd_success || res != 42) return 9;
  printf("threads ok %ld\n", counter);
  return 0;
}
