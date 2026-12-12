/* posix_spawn/posix_spawnp, system and popen on libd: the child runs on a
   stack inside the parent's frame (CLONE_VM|CLONE_VFORK) until exec.  */
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

extern char **environ;

int main(void)
{
  pid_t pid;
  int st;
  char *av[] = { "sh", "-c", "exit 7", 0 };
  if (posix_spawn(&pid, "/bin/sh", 0, 0, av, environ) != 0) return 1;
  if (waitpid(pid, &st, 0) != pid || !WIFEXITED(st) || WEXITSTATUS(st) != 7) return 2;
  if (posix_spawnp(&pid, "sh", 0, 0, av, environ) != 0) return 3;
  if (waitpid(pid, &st, 0) != pid || WEXITSTATUS(st) != 7) return 4;
  char *bad[] = { "nope", 0 };
  if (posix_spawnp(&pid, "tzd-no-such-program", 0, 0, bad, environ) == 0) return 5;
  st = system("exit 3");
  if (!WIFEXITED(st) || WEXITSTATUS(st) != 3) return 6;
  FILE *f = popen("echo spawned", "r");
  char line[64] = {0};
  if (!f || !fgets(line, sizeof line, f) || strcmp(line, "spawned\n") != 0) return 7;
  if (pclose(f) != 0) return 8;
  puts("spawn ok");
  return 0;
}
