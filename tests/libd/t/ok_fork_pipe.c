/* fork, a pipe between the processes, wait for the child.  */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void)
{
  int fd[2], st;
  char buf[16] = {0};
  if (pipe(fd)) return 1;
  pid_t p = fork();
  if (p == 0) { write(fd[1], "child", 5); _exit(7); }
  close(fd[1]);
  read(fd[0], buf, sizeof buf - 1);
  waitpid(p, &st, 0);
  printf("%s exit=%d\n", buf, WEXITSTATUS(st));
  return strcmp(buf, "child") || WEXITSTATUS(st) != 7;
}
