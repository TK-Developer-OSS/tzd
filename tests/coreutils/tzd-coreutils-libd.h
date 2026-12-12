/* TzD directives for building coreutils 9.11 against libd (task #83),
   force-included in every file of that build (BUILD_LIBC=libd
   tests/coreutils/build_tzd.sh).  libd is Managed C throughout (musl
   compiled by cc1tzd), so the host-boundary exceptions of
   tzd-coreutils.h (glibc's inline wrappers, gnulib's error replacing
   glibc's) do not apply here.

   - returns_twice (gnulib's headers declare setjmp-like functions with
     the attribute).  */
#pragma tzd returns_twice
