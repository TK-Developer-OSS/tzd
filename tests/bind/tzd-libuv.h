/* TzD directives for libuv (task #90), force-included into every libuv
   file (tests/bind/build_tzd.sh).  atomics: C11 _Atomic and the __atomic
   builtins, as for OpenSSL (tests/openssl/tzd-openssl.h): an atomic access
   is still bounds-checked, and one on a pointer slot goes through the
   bounds table.  */
#pragma tzd atomics
