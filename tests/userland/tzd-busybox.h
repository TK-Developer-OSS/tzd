/* TzD directives for building busybox 1.36.1 unmodified, force-included
   in every file (build_busybox.sh).

   whole_member: these members are, by the source's own layout comments,
   the start of a run of members that one memset / memcpy / loop fills
   ("must be directly before hash[]"): their address keeps the bounds of
   the whole structure instead of the member's.
   - procps_status_t.vsz: procps.c clears from vsz to the end of *sp.
   - md5_ctx_t.total64 (also sha1 and sha256): one memcpy sets total64
     and hash[].
   - sha512_ctx_t.total64: one loop sets total64[2] and hash[8].  */
/* - passdb.def / const_passdb.def (TK 2026-12-06): the shadow table
     "Ssllllllr" fills def[9] with no NUL; the scan ends on the next
     member, off[0], which is 0 for every table (the source says so in
     its comment).  */
// @tzd member=passdb.def group=pwdgrp_def writer=convert_to_struct reach=bytes:10
// @tzd member=const_passdb.def group=pwdgrp_def reach=bytes:10
// @tzd member=procps_status_t.vsz group=procps_scan_fields writer=procps_scan onetime=memset reach=end
// @tzd member=md5_ctx_t.total64 group=hash_ctx writer=sha256_begin,sha512_begin,sha512_end,sha512_hash onetime=memcpy reach=through:hash
// @tzd member=sha512_ctx_t.total64 group=hash_ctx reach=through:hash
/* The writer=/onetime= lists below name every function that reaches past
   the member on the ways the search finds (bin/tzd-flow, task #124):
   the applet's own functions as writers, the general ones (string
   functions, printf, the system calls) as onetime, each level of calls
   written down.  */
/* Trailing arrays declared [1] (task #116): [1] is also how a plain
   one-element array is written, so each one that really continues past
   the struct is named.
   - ino_dev_hash_bucket_struct.name, addr.name: the name is allocated
     after the struct (xzalloc (sizeof (*bucket) + strlen (name))).
   - globals.env_var (tcpudp.c: "actually bigger"), globals.getmntent_buf
     (mount.c): the rest of the common buffer follows.  */
// @tzd member=ino_dev_hash_bucket_struct.name group=ino_dev_name writer=add_to_ino_dev_hashtable,is_in_ino_dev_hashtable onetime=strcpy reach=alloc
// @tzd member=addr.name group=rresolve_cache writer=INET_rresolve onetime=strcpy,xstrdup,strdup reach=alloc
// @tzd member=globals.env_var group=tcpsvd_env writer=tcpudpsvd_main,undo_xsetenv,xsetenv_plain,xsetenv_proto reach=alloc
// @tzd member=globals.getmntent_buf group=mount_buf writer=mount_main,singlemount,nfsmount,parse_mount_options,append_mount_options,match_opt,find_mount_point,mount_it_now onetime=getmntent_r,mount,statvfs,statfs,safe_strncpy,fstatat,fstatat_kstat,printf,puts,strcmp,strncmp,strcasecmp,strncasecmp,strstr,strchr,strrchr,strcpy,strncpy,hasmntopt,is_prefixed_with,bb_strtou,handle_errors,strtoull,strtoul,sscanf,stat,xhost2sockaddr,str2sockaddr,getaddrinfo,inet_pton,memcmp,strnlen,memchr,strlen,xstrdup,strdup,memcpy,stpcpy,strncat,strcat,xasprintf,vasprintf,bb_error_msg,bb_perror_msg,bb_verror_msg,bb_simple_perror_msg,bb_simple_error_msg reach=alloc
/* A header struct as the last member, followed by data in the same
   allocation (task #116):
   - nlmsg_list.h: libnetlink copies the whole message,
     memcpy (&h->h, n, n->nlmsg_len).  */
// @tzd member=nlmsg_list.h group=nlmsg_list writer=ipaddr_list_or_flush,print_selected_addrinfo,store_nlmsg,print_linkinfo,print_addrinfo,parse_rtattr,ll_addr_n2a onetime=memcpy,printf,fputs,fputs_stdout,strncpy,strncpy_IFNAMSIZ,print_queuelen,inet_ntop,memcmp,fnmatch,fnmatch_internal,str_next,strnlen,memchr,mbtowc reach=alloc
/* A base struct as the first member, cast back to the derived type
   (task #116):
   - priv_dumper_t.pub: dump.c hands out &dumper->pub and casts it back.  */
// @tzd member=priv_dumper_t.pub group=dumper writer=alloc_dumper reach=end

/* Members of types that have no name, named by their way in (task #116).
   - len_and_sockaddr.u.sa: &lsa->u.sa stands for whichever address the
     union holds (bind, connect, ...).
   - FUNCTION:req.n: libiproute builds a netlink request in a local
     struct and hands it on through &req.n (addattr, rtnl_talk).  */
// @tzd member=len_and_sockaddr.u.sa group=lsa writer=bind_for_passive_mode,create_and_bind_or_die,create_and_connect_stream_or_die,download_one_url,get_lsa,handle_pasv,handle_port,make_new_session,nfsmount,ping4,singlemount,str2sockaddr,tcpudpsvd_main,xconnect_stream onetime=accept,connect,sendto,bind,getsockname,getpeername,getsockopt,memcpy,getnameinfo,xbind,xconnect,xsendto,sockaddr2str,xmalloc_sockaddr2host,xmalloc_sockaddr2host_noport,xmalloc_sockaddr2hostonly_noport,xmalloc_sockaddr2dotted,xmalloc_sockaddr2dotted_noport reach=end
// @tzd member=ipaddr_modify:req.n group=nlreq writer=ipaddr_modify,iprule_modify,iproute_modify,iproute_get,set_master,set_netns,do_add_or_delete,addattr_l,addattr32,rtnl_talk,parse_rtattr,print_route onetime=memcpy,sendmsg,rt_addr_n2a,inet_ntop,memcmp reach=end
// @tzd member=iprule_modify:req.n group=nlreq reach=end
// @tzd member=iproute_modify:req.n group=nlreq reach=end
// @tzd member=iproute_get:req.n group=nlreq reach=end
// @tzd member=set_master:req.n group=nlreq reach=end
// @tzd member=set_netns:req.n group=nlreq reach=end
// @tzd member=do_add_or_delete:req.n group=nlreq reach=end
