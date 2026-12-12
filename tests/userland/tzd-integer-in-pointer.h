/* Force-included for busybox networking/ifconfig.c only
   (build_busybox.sh): it stores a number in the ifr_data member (a
   char *) with an explicit cast; the kernel reads it as the number.  */
#pragma tzd integer_in_pointer
