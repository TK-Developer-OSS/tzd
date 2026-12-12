/* TzD directives for BIND (task #90), force-included into every BIND
   file (tests/bind/build_tzd.sh).  BIND uses C11 <stdatomic.h> throughout
   (isc/atomic.h) and urcu's uatomic_* (compiler builtins, see
   tzd-urcu.h): an atomic access is still bounds-checked, and one on a
   pointer slot goes through the bounds table.  */
#pragma tzd atomics
