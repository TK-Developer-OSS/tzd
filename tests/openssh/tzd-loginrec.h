/* TzD directive for OpenSSH's loginrec.c (task #116): union login_netinfo
   holds the peer's address as sockaddr, sockaddr_in or sockaddr_storage,
   and the code copies up to sizeof(li->hostaddr) bytes through
   &li->hostaddr.sa.  The member stands for the whole union.
   record_failed_login has getpeername fill it (task #124: found by the
   search; the path of a failed login).  */
// @tzd member=login_netinfo.sa group=login_addr writer=construct_utmp,construct_utmpx,login_set_addr,record_failed_login onetime=memcpy,getpeername reach=end
