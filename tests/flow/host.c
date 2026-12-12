/* The pointer goes to functions of the host's C library, which cc1tzd
   did not compile: the search cannot follow it there.  That fails the
   link, until the group names the functions (host_named.c).  */
// @tzd member=hrec.name group=hnames writer=hfill onetime=memcpy reach=alloc
#include "host.inc"
