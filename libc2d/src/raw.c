/* GCC's own block operations in Managed C units (task #83).

   cc1tzd names GCC's memcpy / memmove / memset library calls
   __tzd_raw_* (tzd-decl.cc): the calls GCC makes by itself to clear a
   large local or copy a large struct, with the native ABI (raw
   addresses in registers).  Those are not user calls -- a user call of
   memset goes to the checked Managed C version -- and the front end
   moves or drops the bounds entries of any pointer slots itself
   (tzd_sh_copy, tzd_sh_clear), so these move bytes only.

   Hand-lowered C: no call may come back out of here as a library call
   (rep movsb / rep stosb).  */

#include <stddef.h>

void *__tzd_raw_memcpy(void *dst, const void *src, size_t n)
{
    void *d = dst;
    __asm__ volatile("rep movsb"
                     : "+D"(d), "+S"(src), "+c"(n) : : "memory");
    return dst;
}

void *__tzd_raw_memmove(void *dst, const void *src, size_t n)
{
    if ((unsigned char *) dst <= (const unsigned char *) src
        || (unsigned char *) dst >= (const unsigned char *) src + n)
        return __tzd_raw_memcpy(dst, src, n);
    /* overlap with dst above src: copy backwards */
    unsigned char *d = (unsigned char *) dst + n - 1;
    const unsigned char *s = (const unsigned char *) src + n - 1;
    __asm__ volatile("std\n\trep movsb\n\tcld"
                     : "+D"(d), "+S"(s), "+c"(n) : : "memory");
    return dst;
}

void *__tzd_raw_memset(void *dst, int c, size_t n)
{
    void *d = dst;
    __asm__ volatile("rep stosb"
                     : "+D"(d), "+c"(n) : "a"(c) : "memory");
    return dst;
}
