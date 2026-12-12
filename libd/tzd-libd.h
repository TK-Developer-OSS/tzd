/* Put first in every unit built on libd (bin/tzd --libd, libd/build.sh):
   there is no host libc, so no declaration names a host object.  */
#pragma tzd libd
