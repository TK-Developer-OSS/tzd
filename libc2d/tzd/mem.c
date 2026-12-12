/* memcpy, memmove, memset of <string.h>, Managed C.  Written from the C
   standard's definitions of the functions (no code from another
   library).  In a file of their own: libd takes these three (its glue
   forwards to them, they move the bounds of the pointers in the bytes)
   and has its own string functions for the rest.  */
#include <c2d_rt.h>

/* memcpy.  Pointers inside the bytes keep their bounds, and heap bytes
   keep whether they were written (task #8): __tzd_copy checks both whole
   ranges first (no partial write), then moves bytes, bounds entries and
   written bits together.  */
// @tzd group=memcpy
void *tzd_memcpy(void *dst, const void *src, size_t n)
{
    __tzd_copy(dst, src, n);
    return dst;
}

/* memmove: the copy direction handles overlap */
// @tzd group=memmove
void *tzd_memmove(void *dst, const void *src, size_t n)
{
    __tzd_copy(dst, src, n);    /* overlap is handled like memmove */
    return dst;
}

/* memset.  No pointer survives memset.  */
// @tzd group=memset
void *tzd_memset(void *dst, int c, size_t n)
{
    unsigned char *d = dst;
    if (n)
        d = __tzd_narrow(d, n);
    for (size_t i = 0; i < n; i++)
        d[i] = (unsigned char) c;
    tzd_sh_clear(dst, n);
    return dst;
}
