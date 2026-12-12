/* The write groups of the kernel (tasks #123, #139 to #141), included by
   tzd-kernel.h in every file cc1tzd compiles.  No kernel source is
   changed for them.

   A group owns memory and names who may write it.  `writer=` names may
   always; `onetime=` names only while a function that holds the group
   calls them, for that one call -- every level of a chain of calls is
   named.  A name is a group name: here the functions' own names, each
   the name of one function in the kernel (the start of the kernel
   stops on a name that is not).  A store into the memory by any other
   function stops the kernel, whatever pointer it came through.

   pagecache: the pages that hold the contents of files (a folio with a
   file's mapping; tmpfs and ramfs here -- this kernel has no block
   devices).  What a process may change in a file goes through write();
   the kernel itself fills, zeroes and truncates.  Nothing else writes
   these pages: not a socket, not a pipe, not a cipher working in place
   on pages it was handed.

     who holds it (writer=)
       generic_perform_write        write() and splice into a file
                                    (mm/filemap.c)
       shmem_get_folio_gfp          a new page of a tmpfs file is zeroed
       shmem_write_end              the rest of a page written in part
       shmem_writepage              a page fallocate made, before it leaves
       shmem_symlink                the target of a long symbolic link
       truncate_inode_partial_folio the tail of a truncated file (mm/truncate.c)
       simple_read_folio, simple_write_begin, simple_write_end
                                    ramfs (fs/libfs.c)
     who they call (onetime=)
       copy_folio_from_iter_atomic, copy_page_from_iter_atomic,
       __copy_from_iter, iterate_and_advance, iterate_and_advance2,
       iterate_ubuf, iterate_iovec, iterate_bvec, iterate_kvec,
       iterate_folioq, iterate_xarray,
       copy_from_user_iter, raw_copy_from_user, copy_user_generic
                                    the bytes of write(), from the process
       memcpy_from_iter, memcpy     the bytes of write(), from the kernel
                                    (a pipe, the initramfs)
       clear_highpage, clear_page   a page zeroed
       folio_zero_range, folio_zero_segment, folio_zero_segments,
       zero_user_segments, memset   a part of a page zeroed

   Not tested (the processor writes, not a function of the kernel): what
   a process writes through its own mapping of a file, and what a device
   writes.  A page reached through another mapping of the kernel (vmap)
   is not recognized.  */
// @tzd memory=pagecache group=pagecache writer=generic_perform_write,page_symlink,nd_terminate_link,__access_remote_vm,shmem_get_folio_gfp,shmem_write_end,shmem_writepage,shmem_symlink,truncate_inode_partial_folio,simple_read_folio,simple_write_begin,simple_write_end onetime=copy_folio_from_iter_atomic,copy_page_from_iter_atomic,__copy_from_iter,iterate_and_advance,iterate_and_advance2,iterate_ubuf,iterate_iovec,iterate_bvec,iterate_kvec,iterate_folioq,iterate_xarray,copy_from_user_iter,raw_copy_from_user,copy_user_generic,memcpy_from_iter,memcpy,clear_highpage,clear_page,folio_zero_range,folio_zero_segment,folio_zero_segments,zero_user_segments,memset

/* The settings an administrator changes through /proc/sys (task #142).
   A write to the file is the regular way: proc_sys_call_handler calls
   the handler of the setting, and the handlers below it store the new
   value.  Nothing else in the kernel writes these variables after the
   start (the functions that read an option of the command line are
   named too: disable_randmaps, file_caps_disable).  A group for all of
   them: the same path writes each.  */
// @tzd variable=kptr_restrict group=kernel_settings writer=proc_sys_call_handler,update_mmap_min_addr,disable_randmaps,file_caps_disable onetime=proc_dointvec_minmax_sysadmin,proc_dointvec_minmax_coredump,mmap_min_addr_handler,proc_cap_handler,proc_dointvec,proc_dointvec_minmax,do_proc_dointvec,__do_proc_dointvec,do_proc_dointvec_conv,do_proc_dointvec_minmax_conv,proc_doulongvec_minmax,do_proc_doulongvec_minmax,__do_proc_doulongvec_minmax,proc_dostring,_proc_do_string
// @tzd variable=dmesg_restrict group=kernel_settings
// @tzd variable=randomize_va_space group=kernel_settings
// @tzd variable=mmap_min_addr group=kernel_settings
// @tzd variable=dac_mmap_min_addr group=kernel_settings
// @tzd variable=suid_dumpable group=kernel_settings
// @tzd variable=sysctl_protected_symlinks group=kernel_settings
// @tzd variable=sysctl_protected_hardlinks group=kernel_settings
// @tzd variable=sysctl_protected_fifos group=kernel_settings
// @tzd variable=sysctl_protected_regular group=kernel_settings
// @tzd variable=sysctl_perf_event_paranoid group=kernel_settings
// @tzd variable=overflowuid group=kernel_settings
// @tzd variable=overflowgid group=kernel_settings
// @tzd variable=poweroff_cmd group=kernel_settings
// @tzd variable=usermodehelper_bset group=kernel_settings
// @tzd variable=usermodehelper_inheritable group=kernel_settings
// @tzd variable=file_caps_enabled group=kernel_settings
/* The tables of sysctl keep the address of a setting in member data
   of struct ctl_table, a pointer with no type: the search for the
   writers of the group's memory (bin/tzd-flow, task #144) stops there,
   and the group states it.  The handlers that take the address from
   the table and store through it are the group's onetime names above;
   any other function that does is stopped at run time.  */
// @tzd kept=ctl_table.data group=kernel_settings

/* The credentials of the tasks (task #142): who a task is (the user
   and group ids, the capabilities, the supplementary groups, the
   owning user) -- members uid to group_info of each struct cred of the
   cache named "cred" (the kernel's cred_jar).  The count of users and the RCU link are not part of
   it: generic code writes them.
   The writers are the functions that make a new set of credentials or
   set its members; the slab allocator's functions write an object
   when one of those allocates or releases it (one level at a time,
   down to memset, memcpy and the wipe at the release).  */
// @tzd memory=slab:cred fields=cred.uid..group_info group=cred_identity writer=prepare_creds,prepare_exec_creds,prepare_kernel_cred,cred_alloc_blank,set_cred_ucounts,set_create_files_as,put_cred_rcu,__sys_setregid,__sys_setgid,set_user,__sys_setreuid,__sys_setuid,__sys_setresuid,__sys_setresgid,__sys_setfsuid,__sys_setfsgid,set_groups,call_usermodehelper_exec_async,bprm_fill_uid,access_override_creds,cap_capset,get_file_caps,bprm_caps_from_vfs_caps,handle_privileged_root,cap_bprm_creds_from_file,cap_emulate_setxuid,cap_task_fix_setuid,cap_prctl_drop,cap_task_prctl onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* The credentials a task acts with (task #148): the three pointers of
   each struct task_struct of the cache named "task_struct" -- members
   ptracer_cred, real_cred and cred.  The group of the credentials
   guards what a struct cred says; this one guards which struct cred a
   task points at.
   The writers are the functions of kernel/cred.c that give a task its
   credentials, replace them, override them for a while and take them
   away, the ones of ptrace that note the tracer's, and the copy of the
   whole task at fork; the slab allocator's functions write an object
   when the task is allocated or released (one level at a time, as for
   the credentials).
   The first task (init_task) is not an object of the cache: it is not
   part of the group.  */
// @tzd memory=slab:task_struct fields=task_struct.ptracer_cred..cred group=task_cred writer=copy_creds,commit_creds,exit_creds,override_creds,revert_creds,__ptrace_link,__ptrace_unlink,ptrace_init_task,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad

/* What a task can see (task #149): the pointers of each struct
   task_struct to its root and working directory (fs), its table of
   open files (files) and its namespaces (nsproxy), and what those
   point at -- the root and the working directory of a struct fs_struct
   (cache "fs_cache"), the namespaces of a struct nsproxy (cache
   "nsproxy") -- and the credentials an open file was opened with
   (member f_cred of a struct file, cache "filp").
   The writers are the functions that give a task these at fork, share
   or unshare them, replace them (chroot, chdir, setns) and take them
   away at exit; the slab allocator's functions write an object when
   one of those allocates or releases it (one level at a time).
   The first task's objects (init_task, init_fs, init_nsproxy) are not
   objects of the caches: they are not part of the groups.  */
// @tzd memory=slab:task_struct fields=task_struct.fs..nsproxy group=task_world writer=copy_fs,exit_fs,ksys_unshare,unshare_fs_struct,copy_files,exit_files,__close_range,unshare_files,copy_namespaces,switch_task_namespaces,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad
// @tzd memory=slab:fs_cache fields=fs_struct.root..pwd group=fs_root writer=set_fs_root,set_fs_pwd,copy_fs_struct,copy_mnt_ns,chroot_fs_refs,free_fs_struct onetime=replace_path,kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:nsproxy fields=nsproxy.uts_ns..cgroup_ns group=nsproxy_set writer=create_new_namespaces,create_nsproxy,mntns_install,free_nsproxy,init_mount_tree onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:filp fields=file.f_cred group=file_cred writer=init_file,alloc_empty_file,alloc_empty_file_noaccount,file_free onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* Who a task is and what it may use (task #150): its process and
   thread group numbers (pid, tgid), its parents (real_parent, parent),
   its pointers to the signal state it shares with its threads (signal,
   sighand); the limits of resources of a process (member rlim of a
   struct signal_struct, cache "signal_cache"); where the table of a
   process's open files is (member fdt of a struct files_struct, cache
   "files_cache"; the table itself is not part of the group: pointers
   to it travel where the search cannot follow); and which file a name
   stands for (members d_parent, d_name and d_inode of a struct
   dentry, cache "dentry").
   The writers are the functions that set these at fork, exec and
   exit, at ptrace, at setrlimit, when the table of files grows, and
   the functions of fs/dcache.c that make, move and release a name.  */
// @tzd memory=slab:task_struct fields=task_struct.pid..tgid group=task_ids writer=copy_process,exchange_tids,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad
// @tzd memory=slab:task_struct fields=task_struct.real_parent..parent group=task_family writer=copy_process,forget_original_parent,__ptrace_link,__ptrace_unlink,ptrace_init_task,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad
// @tzd memory=slab:task_struct fields=task_struct.signal..sighand group=task_signal writer=copy_signal,copy_sighand,__exit_signal,unshare_sighand,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad
// @tzd memory=slab:signal_cache fields=signal_struct.rlim group=rlimits writer=do_prlimit,copy_signal,free_signal_struct,finalize_exec,fork_init,check_process_timers,check_thread_timers onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:files_cache fields=files_struct.fdt group=files_table writer=dup_fd,expand_fdtable,put_files_struct onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:dentry fields=dentry.d_parent..d_inode group=dentry_target writer=__d_alloc,__d_move,d_alloc,d_alloc_cursor,d_alloc_parallel,copy_name,d_mark_tmpfile,swap_names,__d_clear_type_and_inode,__d_set_inode_and_type,__d_free,__d_free_external,dentry_free onetime=kmem_cache_alloc_lru_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* How a file was opened, where a signal goes, and a task's memory
   (task #151): the mode and the table of operations of an open file
   (members f_mode and f_op of a struct file, cache "filp"); what a
   process does at each signal (member action of a struct
   sighand_struct, cache "sighand_cache"); a task's pointers to its
   address space (mm, active_mm) and to its kernel stack (stack).
   The writers are the functions that open a file and the open
   functions of the file systems and drivers that set its mode;
   sigaction and the functions that reset a handler; fork, exec, exit,
   the switch of the address space and a kernel thread's use of one.  */
// @tzd memory=slab:filp fields=file.f_mode..f_op group=file_mode writer=init_file,alloc_empty_file,alloc_empty_file_noaccount,alloc_empty_backing_file,file_free,do_dentry_open,file_init_path,__do_pipe_flags,__do_sys_fsmount,__do_sys_memfd_create,__do_sys_timerfd_create,anon_inode_getfile_fmode,do_eventfd,do_signalfd4,generic_fadvise,kernfs_fop_open,lookup_open,memory_open,nonseekable_open,open_detached_copy,pipe_clear_nowait,proc_reg_open,ptmx_open,seq_open,shmem_file_open,sock_alloc_file,stream_open,__tty_hangup,chrdev_open,misc_open,tty_open onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:sighand_cache fields=sighand_struct.action group=sig_actions writer=do_sigaction,flush_signal_handlers,force_sig_info_to_task,get_signal,copy_sighand,__cleanup_sighand,unshare_sighand,ignore_signals,kernel_sigaction onetime=sigemptyset,kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:task_struct fields=task_struct.mm..active_mm group=task_mm writer=copy_mm,exec_mmap,exit_mm,kthread_use_mm,kthread_unuse_mm,context_switch,cpu_init,finish_cpu,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad
// @tzd memory=slab:task_struct fields=task_struct.stack group=task_stack writer=alloc_thread_stack_node,free_thread_stack,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad

/* An address space (task #152): members of each struct mm_struct of
   the cache "mm_struct" -- its size and its top page table (task_size,
   pgd); the user namespace it belongs to and the file it runs
   (user_ns, exe_file); where its code, data, heap, stack and
   arguments are (start_code to env_end).
   The writers are the functions that make an address space (fork,
   exec), give it its page table, load a program into it, move its
   heap, and prctl; and the ones that release it.  */
// @tzd memory=slab:mm_struct fields=mm_struct.task_size..pgd group=mm_top writer=setup_new_exec,mm_alloc_pgd,pgd_alloc,mm_init,mm_alloc,dup_mm,__mmdrop onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:mm_struct fields=mm_struct.user_ns..exe_file group=mm_owner writer=would_dump,dup_mm_exe_file,replace_mm_exe_file,set_mm_exe_file,mm_init,mm_alloc,dup_mm,__mmdrop onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:mm_struct fields=mm_struct.start_code..env_end group=mm_layout writer=load_elf_binary,prctl_set_mm,__do_sys_brk,setup_arg_pages,create_elf_tables,mm_init,mm_alloc,dup_mm,__mmdrop onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* Whose a file is and what may be done with it (task #153): members
   i_mode, i_opflags, i_uid and i_gid of every struct inode -- of the
   cache "inode_cache", and of the caches of the file systems that
   keep an inode inside an object of their own (proc, tmpfs, sockets).
   The writers are the functions that make an inode and set its owner
   and mode, chmod and chown (setattr_copy), and the functions of the
   file systems that fill in an inode; the functions that allocate and
   release an inode, with the slab allocator's functions below them.  */
// @tzd memory=slab:inode_cache fields=inode.i_mode..i_gid group=inode_owner writer=__do_sys_memfd_create,alloc_anon_inode,d_flags_for_inode,devpts_fill_super,devpts_pty_new,do_inode_permission,fsstack_copy_attr_all,get_pipe_inode,i_gid_update,i_gid_write,i_uid_update,i_uid_write,init_special_inode,inode_fsgid_set,inode_fsuid_set,inode_init_always_gfp,inode_init_owner,kernfs_refresh_inode,make_bad_inode,make_empty_dir_inode,mknod_ptmx,mptcp_subflow_create_socket,nsfs_init_inode,pid_update_inode,pidfs_init_inode,prepare_anon_dentry,proc_get_inode,proc_pid_make_inode,proc_setup_self,proc_setup_thread_self,proc_sys_make_inode,pseudo_fs_fill_super,set_default_inode_attr,set_inode_attr,setattr_copy,shmem_fill_super,simple_fill_super,sock_alloc,tid_fd_update_inode,update_ptmx_mode,vfs_readlink,alloc_inode,proc_alloc_inode,shmem_alloc_inode,sock_alloc_inode,free_inode_nonrcu,proc_free_inode,shmem_free_in_core_inode,sock_free_inode,inode_init_once,__shmem_get_inode,ipc_set_ownership,net_ctl_set_ownership,task_dump_owner onetime=kmem_cache_alloc_lru_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:proc_inode_cache fields=proc_inode.vfs_inode.i_mode..i_gid group=inode_owner
// @tzd memory=slab:shmem_inode_cache fields=shmem_inode_info.vfs_inode.i_mode..i_gid group=inode_owner
// @tzd memory=slab:sock_inode_cache fields=socket_alloc.vfs_inode.i_mode..i_gid group=inode_owner

/* A mapping in an address space (task #158): members of each struct
   vm_area_struct of the cache "vm_area_struct" -- whose it is
   and what access it gives (vm_mm, vm_page_prot, and the flags); what
   it maps (vm_ops, vm_pgoff, vm_file, vm_private_data).
   The addresses it covers (vm_start, vm_end) are not in a group: they
   share their bytes with the RCU link of a mapping that waits to be
   freed (vm_rcu, a union), and the RCU code of any caller writes that
   link.
   The writers are the functions of mm/ that make, split, merge, grow
   and copy a mapping and set its flags and protection, and the mmap
   functions of the file systems and drivers that set what it maps.  */
// @tzd memory=slab:vm_area_struct fields=vm_area_struct.vm_mm..vm_page_prot group=vma_prot writer=__bprm_mm_init,__install_special_mapping,__mmap_region,dma_direct_mmap,do_brk_flags,dup_mmap,pci_mmap_resource_range,vm_flags_clear,vm_flags_init,vm_flags_reset_once,vm_flags_set,vma_set_page_prot,vm_area_alloc,vm_area_dup,__vm_area_free,vma_init onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:vm_area_struct fields=vm_area_struct.__vm_flags group=vma_prot
// @tzd memory=slab:vm_area_struct fields=vm_area_struct.vm_ops..vm_private_data group=vma_file writer=__install_special_mapping,__mmap_region,__split_vma,commit_merge,expand_downwards,generic_file_mmap,insert_vm_struct,kernfs_fop_mmap,mmap_file,packet_mmap,pci_mmap_resource_range,perf_mmap,proc_bus_pci_mmap,remap_pfn_range_internal,shm_mmap,shmem_mmap,shmem_zero_setup,tcp_mmap,vma_close,vma_set_anonymous,vma_set_file,vma_set_range,vm_area_alloc,vm_area_dup,__vm_area_free,vma_init onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* The page tables of the processes (task #142): the pages the kernel
   marks as page tables (the tables below the top one of each process;
   the kernel's own tables and the top table carry no mark).  An entry
   decides what a process may read, write and run.
   The writers are the functions of the architecture that set, clear
   and change an entry; everything else in the kernel changes a page
   table through them.  The bit operations are named for the call by
   the function that clears the accessed bit.  */
// @tzd memory=pagetable group=pagetable writer=native_set_pte,native_set_pmd,native_set_pud,native_set_p4d,native_set_pgd,native_ptep_get_and_clear,native_pmdp_get_and_clear,native_pudp_get_and_clear,ptep_set_wrprotect,pmdp_set_wrprotect,ptep_test_and_clear_young,pmdp_test_and_clear_young,pudp_test_and_clear_young onetime=test_and_clear_bit,arch_test_and_clear_bit

/* The reach of a member, kept at run time (task #143): a member
   annotated here keeps its own bounds in every pointer, and only the
   functions that hold its group go past it, inside the reach.

   The one member so far is the check's own (kc2d/tzd_selftest.c,
   tzd_selftest=12..17): name of struct tzd_rc_obj reaches through
   member more.  */
// @tzd member=tzd_rc_obj.name group=tzd_selftest_reach writer=tzd_rc_holder,tzd_rc_second,tzd_rc_stack onetime=tzd_rc_fill,memset reach=through:more

/* A mount (task #161): members of each struct mount of the cache
   "mnt_cache" -- where it is mounted (mnt_parent, mnt_mountpoint) and
   what it shows (the root of the tree and the superblock, mnt.mnt_root
   and mnt.mnt_sb).  The writers are the functions of fs/namespace.c
   that make, copy, attach and detach a mount.  */
// @tzd memory=slab:mnt_cache fields=mount.mnt_parent..mnt_mountpoint group=mount_place writer=clone_mnt,copy_tree,mnt_set_mountpoint,unhash_mnt,vfs_create_mount,alloc_vfsmnt,free_vfsmnt onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:mnt_cache fields=mount.mnt.mnt_root..mnt_sb group=mount_target writer=clone_mnt,vfs_create_mount,alloc_vfsmnt,free_vfsmnt onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* What an open file points at (task #161): members f_mapping, f_inode
   and f_path of each struct file of the cache "filp".  The writers are
   the functions that open a file and set where it leads.  */
// @tzd memory=slab:filp fields=file.f_mapping group=file_target writer=__anon_inode_getfile,alloc_file_clone,do_dentry_open,file_init_path,proc_bus_pci_open,sysfs_kf_bin_open,atomic_open,finish_no_open,finish_open,kernel_file_open,vfs_open,vfs_tmpfile,init_file,alloc_empty_file,alloc_empty_file_noaccount,alloc_empty_backing_file,file_free onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:filp fields=file.f_inode group=file_target
// @tzd memory=slab:filp fields=file.f_path group=file_target

/* What an inode does and where it belongs (task #162): members i_op,
   i_sb and i_mapping, and i_fop, of every struct inode -- of the cache
   "inode_cache" and of the caches of the file systems that keep an
   inode inside an object of their own (proc, tmpfs, sockets).  i_fop
   shares its bytes with free_inode (a union), set when the inode is
   released.  The writers are the functions that make an inode and the
   functions of the file systems that set its operations.  */
// @tzd memory=slab:inode_cache fields=inode.i_op..i_mapping group=inode_ops writer=__shmem_get_inode,alloc_inode,cd_forget,destroy_inode,devpts_fill_super,generic_shutdown_super,get_pipe_inode,init_special_inode,inode_init_always_gfp,inode_init_once,kernfs_init_inode,make_bad_inode,make_empty_dir_inode,nsfs_init_inode,pidfs_init_inode,proc_fd_instantiate,proc_fdinfo_instantiate,proc_get_inode,proc_map_files_instantiate,proc_ns_instantiate,proc_pid_instantiate,proc_pid_make_inode,proc_pident_instantiate,proc_setup_self,proc_setup_thread_self,proc_sys_make_inode,proc_task_instantiate,ramfs_get_inode,shmem_symlink,simple_fill_super,sock_alloc onetime=kmem_cache_alloc_lru_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy
// @tzd memory=slab:inode_cache fields=inode.i_fop group=inode_ops
// @tzd memory=slab:proc_inode_cache fields=proc_inode.vfs_inode.i_op..i_mapping group=inode_ops
// @tzd memory=slab:proc_inode_cache fields=proc_inode.vfs_inode.i_fop group=inode_ops
// @tzd memory=slab:shmem_inode_cache fields=shmem_inode_info.vfs_inode.i_op..i_mapping group=inode_ops
// @tzd memory=slab:shmem_inode_cache fields=shmem_inode_info.vfs_inode.i_fop group=inode_ops
// @tzd memory=slab:sock_inode_cache fields=socket_alloc.vfs_inode.i_op..i_mapping group=inode_ops
// @tzd memory=slab:sock_inode_cache fields=socket_alloc.vfs_inode.i_fop group=inode_ops

/* Which scheduler runs a task (task #163): member sched_class of each
   struct task_struct of the cache "task_struct".  The writers are the
   functions of the scheduler that set a task's class, and the
   functions that make and release a task.  */
// @tzd memory=slab:task_struct fields=task_struct.sched_class group=task_sched writer=__sched_setscheduler,arch_dup_task_struct,init_idle,rt_mutex_setprio,sched_fork,sched_set_stop_task,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad

/* Which session, process group and terminal a process belongs to
   (task #164): members pids, tty_old_pgrp, leader and tty of each
   struct signal_struct of the cache "signal_cache".  The writers are
   the functions that change a process's session, group and
   controlling terminal, and the functions that make and release the
   object.  */
// @tzd memory=slab:signal_cache fields=signal_struct.pids..tty group=session_tty writer=__change_pid,__exit_signal,__proc_set_tty,copy_process,disassociate_ctty,init_task_pid,ksys_setsid,proc_clear_tty,tty_signal_session_leader,copy_signal,free_signal_struct onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* What a name in the directory tree does and where it belongs (task
   #165): members d_op and d_sb of each struct dentry of the cache
   "dentry".  The writers are the functions that make a dentry and set
   its operations, and the functions that release it.  */
// @tzd memory=slab:dentry fields=dentry.d_op..d_sb group=dentry_ops writer=d_set_d_op,__d_alloc,__d_free,__d_free_external,dentry_free onetime=kmem_cache_alloc_lru_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* How the out-of-memory killer treats a process (task #166): members
   oom_score_adj and oom_score_adj_min of each struct signal_struct of
   the cache "signal_cache".  The writers are the functions that set
   the adjustment, and the functions that make and release the object.  */
// @tzd memory=slab:signal_cache fields=signal_struct.oom_score_adj..oom_score_adj_min group=oom_adj writer=__set_oom_adj,copy_oom_score_adj,copy_signal,free_signal_struct onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy

/* How a task is run (task #167): member personality of each struct
   task_struct of the cache "task_struct".  The writers are the
   personality system call, the functions that start a new program,
   and the functions that make and release a task.
   The flags a task cannot take back (atomic_flags: no new privileges
   and the like) are not in a group yet: they are written through the
   bit operations of a header (set_bit, arch_set_bit), and naming those
   means compiling every unit again.  */
// @tzd memory=slab:task_struct fields=task_struct.personality group=task_personality writer=__do_sys_personality,begin_new_exec,load_elf_binary,set_personality_64bit,arch_dup_task_struct,alloc_task_struct_node,free_task_struct onetime=kmem_cache_alloc_node_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,set_freepointer,maybe_wipe_obj_freeptr,slab_post_alloc_hook,kmem_cache_free,slab_free,slab_free_hook,do_slab_free,__slab_free,free_to_partial_list,tzd_wipe,memset,memcpy,memcpy_and_pad
