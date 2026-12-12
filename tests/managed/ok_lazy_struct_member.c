/* #pragma tzd lazy_pointer on a structure member (task #83): zlib's
   deflateSetDictionary saves strm->next_in and restores it, before the
   program has set it.  The save does not trap; a real pointer stored
   there still loads with its bounds.  */
#pragma tzd lazy_pointer zs.next_in
#include <stdlib.h>
struct zs { const unsigned char *next_in; unsigned avail_in; };

static int set_dict (struct zs *s, const unsigned char *d)
{
  const unsigned char *next = s->next_in;   /* never set: no trap */
  s->next_in = d;
  int c = s->next_in[1];
  s->next_in = next;
  return c;
}

int main (void)
{
  static const unsigned char dict[] = "ab", in[] = "xyz";
  struct zs s;
  s.avail_in = 0;
  if (set_dict (&s, dict) != 'b')
    return 1;
  s.next_in = in;
  if (s.next_in[2] != 'z')
    return 2;
  return 0;
}
