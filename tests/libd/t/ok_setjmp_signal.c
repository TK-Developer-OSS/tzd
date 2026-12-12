#include <stdio.h>
#include <setjmp.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
static jmp_buf jb;
static sigjmp_buf sjb;
static volatile int got;
static void deep(int n) { if (n == 0) longjmp(jb, 42); deep(n - 1); }
static void on_usr1(int s) { got = s; siglongjmp(sjb, 5); }
int main(void)
{
  int r = setjmp(jb);
  if (r == 0) deep(10);
  printf("longjmp -> %d\n", r);
  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_usr1;
  sigaction(SIGUSR1, &sa, 0);
  int s = sigsetjmp(sjb, 1);
  if (s == 0) { raise(SIGUSR1); printf("not reached\n"); }
  sigset_t cur; sigprocmask(SIG_BLOCK, 0, &cur);
  printf("siglongjmp -> %d sig=%d usr1-blocked=%d\n", s, got, sigismember(&cur, SIGUSR1));
  return 0;
}
