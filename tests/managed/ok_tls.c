/* Thread-local objects (task #83): __thread and _Thread_local, a pointer
   assigned at run time keeps its bounds, the address of a thread-local
   array has the array's bounds.  */
static __thread int counter = 3;
static _Thread_local char name[16];
static __thread char *cur;
int main (void)
{
  counter++;
  name[15] = 'x';
  cur = name;
  return counter == 4 && cur[15] == 'x' && sizeof name == 16 ? 0 : 1;
}
