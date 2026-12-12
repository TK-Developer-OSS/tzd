/* The lists of the kernel's groups (task #139).  Compiled by cc1tzd in
   kernel mode like any kernel file (tests/kernel/tzd-cc.sh force-includes
   tzd-kernel.h, which has the annotations) and linked with kc2d: this is
   the one unit that carries the lists (sections tzd_gl, tzd_grps,
   tzd_mem), so a change of a list recompiles this file and the files
   that define the functions newly named, not the whole kernel.  */
// @tzd unit=groups

/* The types that `// @tzd memory=slab:NAME fields=TYPE.FIRST..LAST`
   and `// @tzd kept=TYPE.MEMBER` name (tzd-kernel-groups.h): cc1tzd
   turns the members into the bytes of each object here, and checks
   that a member stated with kept= is a pointer with no type.  */
#include <linux/cred.h>
#include <linux/sched.h>
#include <linux/sysctl.h>
#include <linux/fs.h>
#include <linux/fs_struct.h>
#include <linux/nsproxy.h>
#include <linux/sched/signal.h>
#include <linux/fdtable.h>
#include <linux/dcache.h>
#include <linux/shmem_fs.h>
#include <net/sock.h>
#include <../fs/proc/internal.h>
#include <../fs/mount.h>

/* kc2d refers to this: the unit is part of every kernel.  */
int tzd_groups_unit_mark = 1;
