/* TzD directives for userspace-rcu (task #90), force-included into every
   urcu file (tests/bind/build_tzd.sh).  urcu is configured with
   --enable-compiler-atomic-builtins, so its uatomic_* operations are the
   typed __atomic builtins (an atomic on a pointer slot goes through the
   bounds table) instead of x86 asm on integers cast back to pointers.  */
#pragma tzd atomics
