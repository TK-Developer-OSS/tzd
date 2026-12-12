/* Force-included for lib/readutmp.c and src/env.c only (build_tzd.sh):
   they store an integer in a char * member with an explicit cast and
   turn it back into a pointer later by adding it to the buffer's base.  */
#pragma tzd integer_in_pointer
