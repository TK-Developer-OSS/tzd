/* Without the pragma, reading a pointer member never set traps at the
   read (task #83: the lazy form is only for the members named).  */
struct zs { const unsigned char *next_in; unsigned avail_in; };

int main (void)
{
  struct zs s;
  s.avail_in = 0;
  const unsigned char *volatile p = s.next_in;
  return p != 0;
}
