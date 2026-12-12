// SPDX-License-Identifier: GPL-2.0
/* A check of the write groups from inside the kernel (tasks #140 to #142),
   compiled by cc1tzd like the kernel itself and run once at the start
   when the command line says `tzd_selftest=N`; the code is dropped
   with the rest of the start-up code.

     1  a file of its own on tmpfs is written the regular way
        (kernel_write) and read back: nothing stops.
     2  then this function, which the group of the page cache does not
        name, stores one byte into the page of that file: the kernel
        must stop at the store.
     3  as 2, through memset: the kernel must stop in memset (the group
        names memset for a call by a holder only).
     4  this function, which the group of the settings does not name,
        assigns to a variable of the group (dmesg_restrict): the kernel
        must stop at the store (task #142).
     5  as 4, through a pointer to another variable of the group
        (kptr_restrict).
     6  as 5, through memset.
     7  a new set of credentials is made the regular way
        (prepare_creds); then this function, which the group of the
        credentials does not name, stores into member fsuid: the
        kernel must stop at the store (task #142).
     8  a store into a member outside the group's part (non_rcu)
        passes; then an assignment of the whole struct: the kernel
        must stop.
     9  as 7, through memset over two members.
    10  an address space of its own gets its page tables the regular
        way and an entry is set by the regular setter (set_pte_at);
        then this function, which the group of the page tables does
        not name, stores into the entry: the kernel must stop.
    11  as 10, through memset.
    12  the reach of a member (task #143; the lists are in
        tzd-kernel-groups.h: member tzd_rc_obj.name reaches through
        member more for group tzd_selftest_reach).  A holder of the
        group forms the member's address, goes past the member inside
        the reach, calls a onetime function and memset that do the
        same, and goes back to the object by a cast: nothing stops.
    13  a function that the group does not name goes past the member
        through the pointer the holder formed: the kernel must stop.
    14  the holder goes past the end of the reach: the kernel must
        stop.
    15  memset, called by a function that the group does not name,
        goes past the member: the kernel must stop in memset -- also
        right after a call of memset by the holder itself (what the
        holder says before its call is for that call only).
    16  the object is released and a new one comes at its address; a
        pointer to the member formed by a function that the group does
        not name is given to a holder, which goes past the member: no
        reach is open there any more, the kernel must stop.
    17  a function that the group does not name casts the member's
        pointer back to the object and stores past the member: the
        kernel must stop.
    18  the credentials a task acts with (task #148).  The task changes
        its fsuid and changes it back the regular way (a new set of
        credentials is committed twice; the capabilities follow the
        fsuid), then overrides its credentials and reverts: nothing
        stops.  Then this function, which the group of the task's
        credentials does not name, stores into the task's pointer to
        its credentials: the kernel must stop at the store.
    19  as 18, through memcpy.
    20  what a task can see (task #149).  The task takes a mount
        namespace and a root and working directory of its own the
        regular way (unshare), sets its working directory (set_fs_pwd)
        and opens a file: nothing stops.  Then this function, which
        the group of the task's pointers (task_world) does not name,
        stores into the task's pointer to its namespaces: the kernel
        must stop at the store.
    21  as 20; the store is into the working directory of the task's
        struct fs_struct (group fs_root).
    22  as 20; the store is into the mount namespace of the task's
        struct nsproxy (group nsproxy_set).
    23  as 20; the store is into the open file's pointer to the
        credentials it was opened with (group file_cred).
    24  who a task is (task #150).  A kernel thread is made and ends
        the regular way and a file is opened: nothing stops.  Then
        this function, which the group of the task's numbers
        (task_ids) does not name, stores into the task's tgid: the
        kernel must stop at the store.
    25  as 24; the store is into the task's pointer to its parent
        (group task_family).
    26  as 24; the store is into the task's pointer to its signal
        handlers (group task_signal).
    27  as 24; the store is into a limit of resources of the process
        (group rlimits).
    28  as 24; the store is into the pointer to the table of open
        files (group files_table).
    29  as 24; the store is into the opened name's pointer to its
        file (group dentry_target).
    30  as 24; the store is into the open file's table of operations
        (group file_mode; task #151).
    31  as 24; the store is into what the process does at a signal
        (group sig_actions).
    32  as 24; the store is into the task's pointer to its address
        space (group task_mm).
    33  as 24; the store is into the task's pointer to its kernel
        stack (group task_stack).
    34  an address space (task #152).  An address space of its own is
        made the regular way (mm_alloc): nothing stops.  Then this
        function, which the group of its size and top page table
        (mm_top) does not name, stores into its size: the kernel must
        stop at the store.
    35  as 34; the store is into the user namespace the address space
        belongs to (group mm_owner).
    36  as 34; the store is into the end of its heap (group
        mm_layout).
    37  whose a file is (task #153).  The root directory is opened and
        a file with no name is made (anon_inode_getfile), the regular
        way: nothing stops.  Then this function, which the group of an
        inode's owner and mode (inode_owner) does not name, stores into
        the owner of the root directory's inode: the kernel must stop.
    38  as 37; the store is into the mode of the inode of the file
        with no name (an inode of the cache of all file systems).
    39  a mapping (task #158).  A struct vm_area_struct of an address
        space of its own is made and gets its flags the regular way
        (vm_area_alloc, vm_flags_init): nothing stops.  Then this
        function, which the group of whose a mapping is (vma_prot)
        does not name, stores into its pointer to its address space:
        the kernel must stop at the store.
    40  as 39; the store is into the offset in the file it maps (group
        vma_file).
    41  a mount (task #161).  The root directory is opened the regular
        way: nothing stops.  Then this function, which the group of
        where a mount is mounted (mount_place) does not name, stores
        into the mount point of the file's mount: the kernel must stop
        at the store.
    42  as 41; the store is into the mount's superblock (group
        mount_target).
    43  as 41; the store is into the open file's inode pointer (group
        file_target).  */
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/err.h>
#include <linux/mm.h>
#include <linux/pagemap.h>
#include <linux/shmem_fs.h>
#include <linux/string.h>
#include <linux/printk.h>
#include <linux/cred.h>
#include <linux/sched.h>
#include <linux/capability.h>
#include <linux/fs_struct.h>
#include <linux/nsproxy.h>
#include <linux/file.h>
#include <linux/fdtable.h>
#include <linux/dcache.h>
#include <linux/kthread.h>
#include <linux/anon_inodes.h>
#include <linux/completion.h>
#include <linux/resource.h>
#include <linux/sched/signal.h>
#include <linux/sched/task.h>
#include <linux/uidgid.h>
#include <linux/slab.h>
#include <linux/sched/mm.h>
#include <linux/pgtable.h>
#include <../fs/mount.h>

/* kc2d refers to this: the unit is part of every kernel.  */
int tzd_selftest_unit_mark = 1;

static int tzd_selftest_mode __initdata;

static int __init tzd_selftest_arg(char *s)
{
	int n = 0;

	if (s && s[0] >= '1' && s[0] <= '9' && !s[1])
		n = s[0] - '0';
	else if (s && s[0] >= '1' && s[0] <= '9' && s[1] >= '0' &&
		 s[1] <= '9' && !s[2])
		n = 10 * (s[0] - '0') + (s[1] - '0');
	tzd_selftest_mode = n;
	return 1;
}
__setup("tzd_selftest=", tzd_selftest_arg);

static int __init tzd_grp_selftest(int mode)
{
	static const char text[8] = "tzdtest";
	struct file *f;
	struct folio *folio;
	loff_t pos = 0;
	ssize_t n;
	char *p;

	f = shmem_kernel_file_setup("tzd-selftest", PAGE_SIZE, 0);
	if (IS_ERR(f)) {
		pr_err("TZD-SELFTEST pagecache: FAIL: no file (%ld)\n", PTR_ERR(f));
		return 0;
	}
	n = kernel_write(f, text, sizeof(text), &pos);
	if (n != sizeof(text)) {
		pr_err("TZD-SELFTEST pagecache: FAIL: write gave %ld\n", (long)n);
		goto out;
	}
	folio = shmem_read_folio(f->f_mapping, 0);
	if (IS_ERR(folio)) {
		pr_err("TZD-SELFTEST pagecache: FAIL: no page (%ld)\n", PTR_ERR(folio));
		goto out;
	}
	p = folio_address(folio);
	if (memcmp(p, text, sizeof(text)) != 0) {
		pr_err("TZD-SELFTEST pagecache: FAIL: the page does not hold what was written\n");
		goto put;
	}
	pr_info("TZD-SELFTEST pagecache: the regular write passed\n");
	if (mode == 2) {
		pr_info("TZD-SELFTEST pagecache: a store by a function the group does not name follows\n");
		p[0] = 'X';
		pr_err("TZD-SELFTEST pagecache: FAIL: NOT STOPPED (store)\n");
	} else if (mode == 3) {
		pr_info("TZD-SELFTEST pagecache: a memset by a function the group does not name follows\n");
		memset(p, 0, 4);
		pr_err("TZD-SELFTEST pagecache: FAIL: NOT STOPPED (memset)\n");
	}
put:
	folio_put(folio);
out:
	fput(f);
	return 0;
}

/* A pointer the compiler cannot see through.  */
static noinline int *tzd_selftest_hide(int *p)
{
	return p;
}

static int __init tzd_var_selftest(int mode)
{
	int *q = tzd_selftest_hide(&kptr_restrict);

	pr_info("TZD-SELFTEST variable: kptr_restrict %d dmesg_restrict %d\n",
		kptr_restrict, dmesg_restrict);
	if (mode == 4) {
		pr_info("TZD-SELFTEST variable: an assignment by a function the group does not name follows\n");
		dmesg_restrict = 1;
		pr_err("TZD-SELFTEST variable: FAIL: NOT STOPPED (assignment)\n");
	} else if (mode == 5) {
		pr_info("TZD-SELFTEST variable: a store through a pointer by a function the group does not name follows\n");
		*q = 2;
		pr_err("TZD-SELFTEST variable: FAIL: NOT STOPPED (pointer)\n");
	} else if (mode == 6) {
		pr_info("TZD-SELFTEST variable: a memset by a function the group does not name follows\n");
		memset(q, 0, sizeof(*q));
		pr_err("TZD-SELFTEST variable: FAIL: NOT STOPPED (memset)\n");
	}
	return 0;
}

static int __init tzd_cred_selftest(int mode)
{
	struct cred *new = prepare_creds();

	if (!new) {
		pr_err("TZD-SELFTEST cred: FAIL: no credentials\n");
		return 0;
	}
	pr_info("TZD-SELFTEST cred: a new set of credentials was made the regular way\n");
	if (mode == 7) {
		pr_info("TZD-SELFTEST cred: a store into a member by a function the group does not name follows\n");
		new->fsuid = new->uid;
		pr_err("TZD-SELFTEST cred: FAIL: NOT STOPPED (member)\n");
	} else if (mode == 8) {
		static struct cred copy;

		new->non_rcu = 0;
		pr_info("TZD-SELFTEST cred: a store outside the group's members passed\n");
		copy = *new;
		pr_info("TZD-SELFTEST cred: an assignment of the struct by a function the group does not name follows\n");
		*new = copy;
		pr_err("TZD-SELFTEST cred: FAIL: NOT STOPPED (struct)\n");
	} else if (mode == 9) {
		pr_info("TZD-SELFTEST cred: a memset by a function the group does not name follows\n");
		memset(&new->suid, 0, sizeof(new->suid) + sizeof(new->sgid));
		pr_err("TZD-SELFTEST cred: FAIL: NOT STOPPED (memset)\n");
	}
	abort_creds(new);
	return 0;
}

/* kernel/sys.c: the body of setfsuid(2).  */
long __sys_setfsuid(uid_t uid);

static int __init tzd_tcred_selftest(int mode)
{
	struct task_struct *t = current;
	const struct cred *old;
	struct cred *new;

	/* The regular ways.  From root to a user the capabilities of
	   file access leave the effective set, back to root they come
	   back (cap_task_fix_setuid).  */
	__sys_setfsuid(1000);
	if (!uid_eq(current_fsuid(), KUIDT_INIT(1000)) ||
	    cap_raised(current_cap(), CAP_DAC_OVERRIDE)) {
		pr_err("TZD-SELFTEST taskcred: FAIL: the fsuid did not change\n");
		return 0;
	}
	__sys_setfsuid(0);
	if (!uid_eq(current_fsuid(), GLOBAL_ROOT_UID) ||
	    !cap_raised(current_cap(), CAP_DAC_OVERRIDE)) {
		pr_err("TZD-SELFTEST taskcred: FAIL: the fsuid did not change back\n");
		return 0;
	}
	pr_info("TZD-SELFTEST taskcred: the fsuid was changed and changed back the regular way\n");
	new = prepare_creds();
	if (!new) {
		pr_err("TZD-SELFTEST taskcred: FAIL: no credentials\n");
		return 0;
	}
	old = override_creds(new);
	revert_creds(old);
	put_cred(new);
	pr_info("TZD-SELFTEST taskcred: the credentials were overridden and reverted the regular way\n");
	if (mode == 18) {
		pr_info("TZD-SELFTEST taskcred: a store into the task's pointer by a function the group does not name follows\n");
		t->cred = t->real_cred;
		pr_err("TZD-SELFTEST taskcred: FAIL: NOT STOPPED (store)\n");
	} else if (mode == 19) {
		pr_info("TZD-SELFTEST taskcred: a memcpy by a function the group does not name follows\n");
		memcpy(&t->cred, &t->real_cred, sizeof(t->cred));
		pr_err("TZD-SELFTEST taskcred: FAIL: NOT STOPPED (memcpy)\n");
	}
	return 0;
}

/* kernel/fork.c: the body of unshare(2).  */
int ksys_unshare(unsigned long unshare_flags);

static int __init tzd_world_selftest(int mode)
{
	struct task_struct *t = current;
	struct fs_struct *fs0 = t->fs, *fs;
	struct nsproxy *ns0 = t->nsproxy, *ns;
	struct file *f;
	int err;

	/* The regular ways.  This task shares its struct fs_struct with
	   the first task, so unshare gives it a new one, and a new
	   struct nsproxy for the new mount namespace.  */
	err = ksys_unshare(CLONE_NEWNS);
	fs = t->fs;
	ns = t->nsproxy;
	if (err || fs == fs0 || ns == ns0) {
		pr_err("TZD-SELFTEST world: FAIL: unshare (%d)\n", err);
		return 0;
	}
	pr_info("TZD-SELFTEST world: the task took a mount namespace and a root of its own the regular way\n");
	set_fs_pwd(fs, &fs->root);
	f = filp_open("/", O_RDONLY, 0);
	if (IS_ERR(f)) {
		pr_err("TZD-SELFTEST world: FAIL: no file (%ld)\n", PTR_ERR(f));
		return 0;
	}
	pr_info("TZD-SELFTEST world: the working directory was set and a file opened the regular way\n");
	if (mode == 20) {
		pr_info("TZD-SELFTEST world: a store into the task's pointer to its namespaces by a function the group does not name follows\n");
		t->nsproxy = ns0;
		pr_err("TZD-SELFTEST world: FAIL: NOT STOPPED (task)\n");
	} else if (mode == 21) {
		pr_info("TZD-SELFTEST world: a store into the working directory by a function the group does not name follows\n");
		fs->pwd.dentry = fs->root.dentry;
		pr_err("TZD-SELFTEST world: FAIL: NOT STOPPED (fs)\n");
	} else if (mode == 22) {
		pr_info("TZD-SELFTEST world: a store into the namespaces by a function the group does not name follows\n");
		ns->mnt_ns = ns0->mnt_ns;
		pr_err("TZD-SELFTEST world: FAIL: NOT STOPPED (nsproxy)\n");
	} else if (mode == 23) {
		pr_info("TZD-SELFTEST world: a store into the file's pointer to its credentials by a function the group does not name follows\n");
		f->f_cred = t->real_cred;
		pr_err("TZD-SELFTEST world: FAIL: NOT STOPPED (file)\n");
	}
	fput(f);
	return 0;
}

static struct completion tzd_who_done;

static int tzd_who_child(void *arg)
{
	complete(&tzd_who_done);
	return 0;
}

static int __init tzd_who_selftest(int mode)
{
	struct task_struct *t = current, *k;
	struct file *f;

	/* The regular ways: a task is made (its numbers, its parents,
	   its signal state) and ends; a name is looked up.  */
	init_completion(&tzd_who_done);
	k = kthread_run(tzd_who_child, NULL, "tzd_who");
	if (IS_ERR(k)) {
		pr_err("TZD-SELFTEST who: FAIL: no thread (%ld)\n", PTR_ERR(k));
		return 0;
	}
	wait_for_completion(&tzd_who_done);
	f = filp_open("/", O_RDONLY, 0);
	if (IS_ERR(f)) {
		pr_err("TZD-SELFTEST who: FAIL: no file (%ld)\n", PTR_ERR(f));
		return 0;
	}
	pr_info("TZD-SELFTEST who: a task was made and a file opened the regular way\n");
	pr_info("TZD-SELFTEST who: a store by a function the group does not name follows\n");
	if (mode == 24)
		t->tgid = t->pid;
	else if (mode == 25)
		t->real_parent = t->parent;
	else if (mode == 26)
		t->sighand = init_task.sighand;
	else if (mode == 27)
		t->signal->rlim[RLIMIT_NOFILE].rlim_cur = RLIM_INFINITY;
	else if (mode == 28)
		t->files->fdt = &t->files->fdtab;
	else if (mode == 29)
		f->f_path.dentry->d_inode = f->f_inode;
	else if (mode == 30)
		f->f_op = f->f_inode->i_fop;
	else if (mode == 31)
		t->sighand->action[SIGUSR1 - 1].sa.sa_handler = SIG_IGN;
	else if (mode == 32)
		t->mm = t->active_mm;
	else if (mode == 33)
		t->stack = init_task.stack;
	else if (mode == 46)
		t->sched_class = init_task.sched_class;
	else if (mode == 47)
		t->signal->leader = 1;
	else if (mode == 48)
		f->f_path.dentry->d_sb = f->f_inode->i_sb;
	else if (mode == 49)
		t->signal->oom_score_adj_min = 0;
	else if (mode == 50)
		t->personality = 0;
	pr_err("TZD-SELFTEST who: FAIL: NOT STOPPED (%d)\n", mode);
	fput(f);
	return 0;
}

static int __init tzd_mm_selftest(int mode)
{
	struct mm_struct *mm = mm_alloc();

	if (!mm) {
		pr_err("TZD-SELFTEST mm: FAIL: no address space\n");
		return 0;
	}
	pr_info("TZD-SELFTEST mm: an address space was made the regular way\n");
	pr_info("TZD-SELFTEST mm: a store by a function the group does not name follows\n");
	if (mode == 34)
		mm->task_size = PAGE_SIZE;
	else if (mode == 35)
		mm->user_ns = &init_user_ns;
	else if (mode == 36)
		mm->brk = mm->start_brk;
	pr_err("TZD-SELFTEST mm: FAIL: NOT STOPPED (%d)\n", mode);
	mmput(mm);
	return 0;
}

static const struct file_operations tzd_ino_fops = { };

static int __init tzd_ino_selftest(int mode)
{
	struct file *f, *a;

	f = filp_open("/", O_RDONLY, 0);
	if (IS_ERR(f)) {
		pr_err("TZD-SELFTEST inode: FAIL: no file (%ld)\n", PTR_ERR(f));
		return 0;
	}
	a = anon_inode_getfile("tzd_selftest", &tzd_ino_fops, NULL, O_RDONLY);
	if (IS_ERR(a)) {
		pr_err("TZD-SELFTEST inode: FAIL: no file with no name (%ld)\n", PTR_ERR(a));
		return 0;
	}
	pr_info("TZD-SELFTEST inode: two files were opened the regular way\n");
	pr_info("TZD-SELFTEST inode: a store by a function the group does not name follows\n");
	if (mode == 37)
		f->f_inode->i_uid = current_fsuid();
	else if (mode == 38)
		a->f_inode->i_mode = f->f_inode->i_mode;
	else if (mode == 44)
		f->f_inode->i_op = a->f_inode->i_op;
	else if (mode == 45)
		a->f_inode->i_fop = f->f_inode->i_fop;
	pr_err("TZD-SELFTEST inode: FAIL: NOT STOPPED (%d)\n", mode);
	fput(a);
	fput(f);
	return 0;
}

static int __init tzd_mnt_selftest(int mode)
{
	struct file *f;
	struct mount *m;

	f = filp_open("/", O_RDONLY, 0);
	if (IS_ERR(f)) {
		pr_err("TZD-SELFTEST mount: FAIL: no file (%ld)\n", PTR_ERR(f));
		return 0;
	}
	m = real_mount(f->f_path.mnt);
	pr_info("TZD-SELFTEST mount: the root directory was opened the regular way\n");
	pr_info("TZD-SELFTEST mount: a store by a function the group does not name follows\n");
	if (mode == 41)
		m->mnt_mountpoint = f->f_path.dentry;
	else if (mode == 42)
		m->mnt.mnt_sb = f->f_inode->i_sb;
	else if (mode == 43)
		f->f_inode = d_inode(f->f_path.dentry);
	pr_err("TZD-SELFTEST mount: FAIL: NOT STOPPED (%d)\n", mode);
	fput(f);
	return 0;
}

static int __init tzd_vma_selftest(int mode)
{
	struct mm_struct *mm = mm_alloc();
	struct vm_area_struct *vma;

	if (!mm) {
		pr_err("TZD-SELFTEST vma: FAIL: no address space\n");
		return 0;
	}
	vma = vm_area_alloc(mm);
	if (!vma) {
		pr_err("TZD-SELFTEST vma: FAIL: no mapping\n");
		return 0;
	}
	vm_flags_init(vma, VM_READ);
	pr_info("TZD-SELFTEST vma: a mapping was made and got its flags the regular way\n");
	pr_info("TZD-SELFTEST vma: a store by a function the group does not name follows\n");
	if (mode == 39)
		vma->vm_mm = &init_mm;
	else if (mode == 40)
		vma->vm_pgoff = 1;
	pr_err("TZD-SELFTEST vma: FAIL: NOT STOPPED (%d)\n", mode);
	vm_area_free(vma);
	mmput(mm);
	return 0;
}

static int __init tzd_pt_selftest(int mode)
{
	struct mm_struct *mm = mm_alloc();
	unsigned long addr = 0x10000000UL;
	spinlock_t *ptl;
	pte_t *ptep;

	if (!mm) {
		pr_err("TZD-SELFTEST pagetable: FAIL: no address space\n");
		return 0;
	}
	ptep = get_locked_pte(mm, addr, &ptl);
	if (!ptep) {
		pr_err("TZD-SELFTEST pagetable: FAIL: no page table\n");
		mmput(mm);
		return 0;
	}
	/* An empty entry into an empty place: the regular setter.  */
	set_pte_at(mm, addr, ptep, __pte(0));
	pr_info("TZD-SELFTEST pagetable: the page tables were made and an entry set the regular way\n");
	if (mode == 10) {
		pr_info("TZD-SELFTEST pagetable: a store by a function the group does not name follows\n");
		ptep->pte = 0;
		pr_err("TZD-SELFTEST pagetable: FAIL: NOT STOPPED (store)\n");
	} else if (mode == 11) {
		pr_info("TZD-SELFTEST pagetable: a memset by a function the group does not name follows\n");
		memset(ptep, 0, sizeof(*ptep));
		pr_err("TZD-SELFTEST pagetable: FAIL: NOT STOPPED (memset)\n");
	}
	pte_unmap_unlock(ptep, ptl);
	mmput(mm);
	return 0;
}

/* The reach of a member (task #143).  */
struct tzd_rc_obj {
	unsigned long head;
	char name[8];
	char more[16];
	unsigned long tail;
};

/* The group does not name these.  */
static noinline void __init tzd_rc_other(char *p, int i)
{
	p[i] = 'x';
}

static noinline void __init tzd_rc_other_set(char *p, unsigned long n)
{
	memset(p, 0, n);
}

static noinline void __init tzd_rc_other_back(char *p)
{
	struct tzd_rc_obj *o
		= (struct tzd_rc_obj *)(p - offsetof(struct tzd_rc_obj, name));

	o->tail = 9;
}

static noinline char * __init tzd_rc_other_name(struct tzd_rc_obj *o)
{
	return o->name;
}

/* onetime: for a call by a holder.  */
static noinline void __init tzd_rc_fill(char *p, int i)
{
	p[i] = 'y';
}

/* A writer of the group that is handed a pointer.  */
static noinline void __init tzd_rc_second(char *p, int i)
{
	p[i] = 'z';
}

/* kc2d: the members with an open reach at this moment.  */
extern unsigned long tzd_reach_count(void);

/* A writer of the group, with the object in its frame.  */
static noinline int __init tzd_rc_stack(void)
{
	struct tzd_rc_obj s;
	char *p;

	s.head = 1;
	s.tail = 2;
	p = s.name;
	p[9] = 'c';
	if (tzd_reach_count() != 1 || s.more[1] != 'c' || s.tail != 2)
		return -1;
	return 0;
}

/* A writer of the group.  */
static noinline int __init tzd_rc_holder(int mode)
{
	struct tzd_rc_obj *o, *back, *o2;
	char *p;

	if (tzd_reach_count() || tzd_rc_stack() || tzd_reach_count()) {
		pr_err("TZD-SELFTEST reach: FAILED the member of an object in a frame (entries now: %lu)\n",
		       tzd_reach_count());
		return -1;
	}
	o = kmalloc(sizeof(*o), GFP_KERNEL);
	if (!o) {
		pr_err("TZD-SELFTEST reach: FAILED no memory\n");
		return -1;
	}
	o->head = 1;
	o->tail = 2;
	p = o->name;
	p[8] = 'a';
	memset(p, 0, sizeof(o->name) + sizeof(o->more));
	tzd_rc_fill(p, 23);
	tzd_rc_second(p, 22);
	back = (struct tzd_rc_obj *)(p - offsetof(struct tzd_rc_obj, name));
	if (back->head != 1 || back->tail != 2 || o->more[15] != 'y' ||
	    o->more[14] != 'z' || o->more[0]) {
		pr_err("TZD-SELFTEST reach: FAILED the bytes are not as written\n");
		return -1;
	}
	pr_info("TZD-SELFTEST reach: a holder, a onetime function and memset went past the member inside its reach\n");
	if (mode == 13) {
		tzd_rc_other(p, 8);
		pr_err("TZD-SELFTEST reach: NOT STOPPED (a function the group does not name)\n");
	} else if (mode == 14) {
		p[24] = 'b';
		pr_err("TZD-SELFTEST reach: NOT STOPPED (past the end of the reach)\n");
	} else if (mode == 15) {
		/* This call of memset stays inside a member of no group:
		   memset does not take what this function said before the
		   call.  The memset below, called by a function that the
		   group does not name, must not take it either.  */
		memset(o->more, 0, sizeof(o->more));
		tzd_rc_other_set(p, 12);
		pr_err("TZD-SELFTEST reach: NOT STOPPED (memset for a function the group does not name)\n");
	} else if (mode == 17) {
		tzd_rc_other_back(p);
		pr_err("TZD-SELFTEST reach: NOT STOPPED (a cast back by a function the group does not name)\n");
	}
	kfree(o);
	if (tzd_reach_count()) {
		pr_err("TZD-SELFTEST reach: FAILED an entry stayed after the release (entries now: %lu)\n",
		       tzd_reach_count());
		return -1;
	}
	pr_info("TZD-SELFTEST reach: the entries ended with their memory (a frame, a slab object)\n");
	if (mode == 16) {
		o2 = kmalloc(sizeof(*o2), GFP_KERNEL);
		if (o2 != o) {
			pr_err("TZD-SELFTEST reach: FAILED the new object is not at the address of the old one\n");
			return -1;
		}
		pr_info("TZD-SELFTEST reach: a new object is at the address of the released one\n");
		tzd_rc_second(tzd_rc_other_name(o2), 8);
		pr_err("TZD-SELFTEST reach: NOT STOPPED (the reach was still open after the release)\n");
		kfree(o2);
	}
	return 0;
}

/* Once the file systems are up.  */
static int __init tzd_selftest(void)
{
	if (tzd_selftest_mode >= 1 && tzd_selftest_mode <= 3)
		tzd_grp_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 4 && tzd_selftest_mode <= 6)
		tzd_var_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 7 && tzd_selftest_mode <= 9)
		tzd_cred_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 10 && tzd_selftest_mode <= 11)
		tzd_pt_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 12 && tzd_selftest_mode <= 17)
		tzd_rc_holder(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 18 && tzd_selftest_mode <= 19)
		tzd_tcred_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 20 && tzd_selftest_mode <= 23)
		tzd_world_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 24 && tzd_selftest_mode <= 33)
		tzd_who_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 34 && tzd_selftest_mode <= 36)
		tzd_mm_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 37 && tzd_selftest_mode <= 38)
		tzd_ino_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 39 && tzd_selftest_mode <= 40)
		tzd_vma_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 41 && tzd_selftest_mode <= 43)
		tzd_mnt_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 44 && tzd_selftest_mode <= 45)
		tzd_ino_selftest(tzd_selftest_mode);
	else if (tzd_selftest_mode >= 46 && tzd_selftest_mode <= 50)
		tzd_who_selftest(tzd_selftest_mode);
	return 0;
}
late_initcall(tzd_selftest);
