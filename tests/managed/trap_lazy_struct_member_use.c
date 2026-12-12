/* #pragma tzd lazy_pointer on a structure member (task #83): the value
   read before the member was set has no bounds: an access through it
   traps.  */
#pragma tzd lazy_pointer zs.next_in
struct zs { const unsigned char *next_in; unsigned avail_in; };

int main (void)
{
  struct zs s;
  s.avail_in = 0;
  const unsigned char *p = s.next_in;
  return p[0];                          /* traps */
}
