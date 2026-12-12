/* kc2d: the kernel-side TzD runtime (task #42).  Linked into vmlinux;
   compiled by plain GCC with the kernel's flags (tests/kernel/build_tzd.sh).

   The same entry points as libc2d's core (shadow.c, pointer.c, regs.c):
     tzd_sh_load/store/record/copy/clear/wipe/match   pointer slots in memory
     tzd_trap                                         stop: panic (TK)
     tzd_vregs_clear                                  no-op (kernel: no SSE)
     tzd_from_native                                  bounds for a raw address
   plus the checked mem and string functions cc1tzd redirects to.

   Bounds table ("影", TK 2026-11-13): a shadow structure shaped like a
   4-level page table over the 48-bit address: 512-entry tables for bits
   47..39, 38..30 and 29..21, then a leaf block per 4 KiB page holding one
   32-byte entry per 8-byte slot (16 KiB).  Tables and leaves come from a
   static pool, not from the page allocator (which is itself compiled by
   TzD and would recurse); an empty pool panics.  Updates run with
   interrupts off (no SMP yet: task #49).

   Calling TzD code from here: a TzD function takes each pointer argument
   as a 24-byte {addr, base, size} record (tzd_ptr below), so panic is
   declared with that type.

   Early boot: __startup_64 runs from the identity mapping, where this
   file's absolute addresses (the pool, the tables) are not mapped yet.
   While running there, the table is not used: loads give the whole low
   address space as bounds, stores only write the slot (要確認, task #42).

   A slot whose value has no matching entry (written as an integer) loads
   like an integer turned into a pointer: tzd_from_native's region bounds
   (要確認, task #42).  */
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/smp.h>
#include <linux/memblock.h>
#include <linux/page-flags.h>
#include <linux/types.h>
#include <linux/irqflags.h>
#include <linux/mm.h>
#include <linux/fs.h>
#include <linux/magic.h>
#include <asm/sections.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/fixmap.h>
#include <asm/cpu_entry_area.h>
#include <linux/sched.h>
#include <linux/sched/task_stack.h>
#include <asm/current.h>
#include <asm/page_64_types.h>
#include <asm/io.h>
/* struct slab / kmem_cache, for the pool statistics (sh_stat_leaf).  */
#include <linux/../../mm/slab.h>

/* The entry points are called by cc1tzd's generated code, which declares
   them itself: no header.  */
#pragma GCC diagnostic ignored "-Wmissing-prototypes"

typedef struct tzd_ptr {
	char *addr;
	char *base;
	unsigned long size;
} tzd_ptr;

/* ---------------------------------------------------------------- trap */

extern void tzd_panic(tzd_ptr fmt, ...) __asm__("panic") __attribute__((noreturn));

static int kc2d_in_trap __section(".data");	/* .bss: see sh_bss_mark */

static bool kc2d_identity(void)
{
	unsigned long rip;

	asm volatile("lea 0(%%rip), %0" : "=r"(rip));
	return rip < __START_KERNEL_map;
}

/* In a function of this runtime that cc1tzd's code calls: the frame
   pointer of that code (the kernel keeps frame pointers).  */
#define kc2d_caller_fp() (*(const unsigned long *)__builtin_frame_address(0))

static __always_inline tzd_ptr kc2d_obj(const char *s, unsigned long n)
{
	tzd_ptr p = { (char *)s, (char *)s, n };
	return p;
}

/* The trap message straight to COM1, before anything else: the console
   may not be up yet (early boot), and panic may trap again.  */
static void kc2d_serial_putc(char c)
{
	unsigned int i;

	for (i = 0; i < 100000; i++)
		if (inb(0x3f8 + 5) & 0x20)	/* transmitter empty */
			break;
	outb(c, 0x3f8);
}

static void kc2d_serial_puts(const char *s)
{
	while (*s) {
		if (*s == '\n')
			kc2d_serial_putc('\r');
		kc2d_serial_putc(*s++);
	}
}

static void kc2d_serial_hex(unsigned long v)
{
	int i;

	kc2d_serial_puts("0x");
	for (i = 60; i >= 0; i -= 4)
		kc2d_serial_putc("0123456789abcdef"[(v >> i) & 15]);
}

static void kc2d_serial_dec(unsigned long v)
{
	char b[21];
	int i = 20;

	b[i] = 0;
	do {
		b[--i] = '0' + v % 10;
		v /= 10;
	} while (v);
	kc2d_serial_puts(b + i);
}

void __noreturn tzd_trap(const char *msg)
{
	static const char fmt[] = "%s";
	unsigned long n = 0;

	kc2d_serial_puts("\n[kc2d] ");
	kc2d_serial_puts(msg);
	kc2d_serial_puts("[kc2d] called from ");
	kc2d_serial_hex((unsigned long)__builtin_return_address(0));
	kc2d_serial_puts("\n");
	{
		/* The callers above, from the frame pointer chain.  */
		unsigned long *fp = __builtin_frame_address(0);
		int k;

		for (k = 0; k < 10 && fp; k++) {
			unsigned long *up = (unsigned long *)fp[0];

			if (up <= fp || (char *)up - (char *)fp > 65536)
				break;
			kc2d_serial_puts("[kc2d]   ");
			kc2d_serial_hex(up[1]);
			kc2d_serial_puts("\n");
			fp = up;
		}
	}

	if (kc2d_identity() || kc2d_in_trap) {
		for (;;)
			asm volatile("cli; ud2; hlt");
	}
	kc2d_in_trap = 1;
	while (msg[n])
		n++;
	tzd_panic(kc2d_obj(fmt, sizeof fmt), kc2d_obj(msg, n + 1));
}

/* An out-of-bounds access found by cc1tzd's check: the access and the
   object's bounds on COM1, then the trap.  */
static void __noreturn kc2d_bounds_stop(const char *msg, const void *addr,
					const void *base, unsigned long size,
					unsigned long n)
{
	kc2d_serial_puts("\n[kc2d] access ");
	kc2d_serial_hex((unsigned long)addr);
	kc2d_serial_puts(" n ");
	kc2d_serial_hex(n);
	kc2d_serial_puts(" object ");
	kc2d_serial_hex((unsigned long)base);
	kc2d_serial_puts(" size ");
	kc2d_serial_hex(size);
	tzd_trap(msg);
}

/* The same from cc1tzd's code in a function that no group names: when
   the object is a member with an open reach, say whose it is (the
   function is not in the lists of that group).  */
static void rc_hint(const char *b, unsigned long s);
void __noreturn tzd_trap_bounds(const char *msg, const void *addr,
				const void *base, unsigned long size,
				unsigned long n)
{
	rc_hint(base, size);
	kc2d_bounds_stop(msg, addr, base, size, n);
}

static void __noreturn kc2d_fail(const char *msg)
{
	tzd_trap(msg);
}

/* Kernel code is built without SSE: no vector register holds a pointer.  */
void tzd_vregs_clear(void)
{
}

/* --------------------------------------------------------------- table */

typedef struct tzd_sh_ent {
	char *addr;		/* value recorded at the last store */
	char *base;
	unsigned long size;
	unsigned long live;
} tzd_sh_ent;

#define SH_LEAF_N	(PAGE_SIZE / 8)			/* slots per page */
#define SH_LEAF_BYTES	(SH_LEAF_N * sizeof(tzd_sh_ent))	/* 16 KiB */
#define SH_POOL_BYTES	(512UL << 20)	/* TK 2026-11-16 (was 192) */

/* The kernel clears .bss only in x86_64_start_kernel (clear_bss), after
   TzD code has already run on the kernel mapping: until then .bss holds
   whatever the decompressor left.  So the table's root and counters are
   in .data, the pool (.bss) is zeroed here as it is handed out, and a
   mark written into .bss tells when clear_bss has wiped the pool: the
   table then starts over (records made before it are gone; such slots
   load as unrecorded values, tzd_sh_load).  */
extern void *__memset(void *, int, size_t);
#define SH_BSS_MARK	0x747a64626f6f7431UL	/* "tzdboot1" */
static char sh_pool[SH_POOL_BYTES] __aligned(PAGE_SIZE);
static unsigned long sh_bss_mark;
static unsigned long sh_pool_used __section(".data");
static void **sh_top[512] __section(".data");
static int sh_inited __section(".data");
enum { ST_DIRECT, ST_VMALLOC, ST_VMEMMAP, ST_IMAGE, ST_OTHER, ST_N };
static unsigned long sh_stat[ST_N] __section(".data");
static unsigned long sh_stat_next __section(".data");
static unsigned long sh_vm_lo __section(".data"), sh_vm_hi __section(".data");
static unsigned long sh_proc_boot __section(".data");	/* sh_stat_proc */
void tzd_sh_init_static(void);

/* The static initializers are registered before the table is first used
   (after the switch to the kernel mapping), and again after clear_bss.  */
/* The leaf of the last pages looked up (task #69: the four-level walk was
   a fifth of the kernel's time).  One word per cache line, so a reader
   needs no lock against an interrupt: it takes the leaf pointer and
   checks, in sh_leaf_pg, that this leaf is the one of the page it wants.
   sh_leaf_pg[pool page of a leaf] = the page it describes, written once
   when the leaf is made and never changed (leaves are never freed).  */
#define SH_LC_N		1024
static tzd_sh_ent *sh_lc[SH_LC_N] __section(".data");
static unsigned long sh_leaf_pg[SH_POOL_BYTES >> PAGE_SHIFT];
#define SH_LC_H(pg)	(((pg) ^ ((pg) >> 10)) & (SH_LC_N - 1))

static __always_inline void sh_ready(void)
{
	if (unlikely(sh_inited && sh_bss_mark != SH_BSS_MARK)) {
		unsigned int i;

		for (i = 0; i < ARRAY_SIZE(sh_top); i++)
			sh_top[i] = NULL;
		for (i = 0; i < SH_LC_N; i++)
			sh_lc[i] = NULL;
		sh_pool_used = 0;
		sh_inited = 0;
		for (i = 0; i < ARRAY_SIZE(sh_stat); i++)
			sh_stat[i] = 0;
		sh_stat_next = 0;
		sh_vm_lo = sh_vm_hi = 0;
		sh_proc_boot = 0;
	}
	if (unlikely(!sh_inited)) {
		sh_inited = 1;
		sh_bss_mark = SH_BSS_MARK;
		tzd_sh_init_static();
	}
}

static void sh_stat_proc_dump(int top);

static void *sh_alloc(unsigned long n)
{
	void *p;

	if (sh_pool_used + n > SH_POOL_BYTES) {
		static int dumped __section(".data");

		if (!dumped) {	/* once: the dump itself must not re-enter */
			dumped = 1;
			kc2d_serial_puts("\n[kc2d] table full; leaves so far:\n");
			sh_stat_proc_dump(0);
		}
		kc2d_fail("tzd: the kernel pointer bounds table is full\n");
	}
	p = sh_pool + sh_pool_used;
	sh_pool_used += n;
	__memset(p, 0, n);	/* .bss may not be cleared yet */
	return p;
}

static __always_inline unsigned long sh_index_check(const void *slot)
{
	unsigned long a = (unsigned long)slot;

	if (a & 7)
		kc2d_fail("tzd: pointer slot is not 8-byte aligned\n");
	/* 48-bit canonical addresses (4-level paging).  */
	if ((long)a >> 47 != 0 && (long)a >> 47 != -1)
		kc2d_fail("tzd: pointer slot outside the 48-bit address space\n");
	return a;
}

#define SH_I1(a)	(((a) >> 39) & 511)
#define SH_I2(a)	(((a) >> 30) & 511)
#define SH_I3(a)	(((a) >> 21) & 511)
#define SH_I4(a)	(((a) >> 12) & 511)
#define SH_IS(a)	(((a) >> 3) & (SH_LEAF_N - 1))

/* Entry for slot, or NULL when none exists.  */
static __always_inline tzd_sh_ent *sh_cached(unsigned long a)
{
	unsigned long pg = a >> PAGE_SHIFT;
	tzd_sh_ent *l = READ_ONCE(sh_lc[SH_LC_H(pg)]);

	if (l && sh_leaf_pg[((char *)l - sh_pool) >> PAGE_SHIFT] == pg)
		return l;
	return NULL;
}

static tzd_sh_ent *sh_find(const void *slot)
{
	unsigned long a = sh_index_check(slot);
	void **t2, **t3, **t4;
	tzd_sh_ent *leaf;

	sh_ready();

	leaf = sh_cached(a);
	if (leaf)
		return &leaf[SH_IS(a)];
	t2 = sh_top[SH_I1(a)];
	if (!t2)
		return NULL;
	t3 = t2[SH_I2(a)];
	if (!t3)
		return NULL;
	t4 = t3[SH_I3(a)];
	if (!t4)
		return NULL;
	leaf = t4[SH_I4(a)];
	if (!leaf)
		return NULL;
	WRITE_ONCE(sh_lc[SH_LC_H(a >> PAGE_SHIFT)], leaf);
	return &leaf[SH_IS(a)];
}

/* Pool use by kernel address range (task #59 investigation: what fills
   the table).  Leaves are counted per range; every 8 MiB of pool growth
   one line on the serial console, plus the lowest/highest vmalloc leaf
   (vmalloc'd kernel stacks marching through the range would show as a
   rising maximum).  */
/* Direct-map leaves by page kind, and by slab cache.  */
#define SH_NC 24
static unsigned long sh_pg_slab __section(".data"), sh_pg_table __section(".data"),
	sh_pg_other __section(".data");
static struct kmem_cache *sh_cache[SH_NC] __section(".data");
/* The name is copied when the cache is first seen: a cache can be
   destroyed later (its kmem_cache freed and wiped), and the pointer kept
   here only identifies it (a new cache at the same address counts on).  */
static char sh_cache_nm[SH_NC][24] __section(".data");
static unsigned long sh_cache_n[SH_NC] __section(".data");

static void sh_stat_page(unsigned long a)
{
	struct page *pg;
	struct folio *f;
	struct kmem_cache *c;
	int i;

	if (!sh_bss_mark || !virt_addr_valid((void *)a)) {
		sh_pg_other++;
		return;
	}
	pg = virt_to_page((void *)a);
	f = page_folio(pg);
	if (folio_test_slab(f)) {
		sh_pg_slab++;
		c = ((struct slab *)f)->slab_cache;	/* folio_slab() */
		for (i = 0; i < SH_NC; i++) {
			if (sh_cache[i] == c || !sh_cache[i]) {
				if (!sh_cache[i]) {
					const char *n = c->name ? c->name : "?";
					int j;

					for (j = 0; j < 23 && n[j]; j++)
						sh_cache_nm[i][j] = n[j];
					sh_cache_nm[i][j] = 0;
				}
				sh_cache[i] = c;
				sh_cache_n[i]++;
				return;
			}
		}
	} else if (PageTable(pg)) {
		sh_pg_table++;
	} else {
		sh_pg_other++;
	}
}

/* Leaves by the process that created them (TK 2026-11-16: the breakdown
   per pid).  A leaf is charged to the task whose pointer store first
   touched that 4 KiB page, keyed by (tgid, comm) so a fork and its exec
   show apart; later users of the same page (a slab page reused by another
   process) are not charged.  Before the scheduler is up: "boot"; outside
   task context (irq, softirq, NMI): "irq".  */
#define SH_NP 128
struct sh_proc {
	int tgid;
	char comm[TASK_COMM_LEN];
	unsigned long n;
};
static struct sh_proc sh_proc[SH_NP] __section(".data");
static unsigned long sh_proc_irq __section(".data"), sh_proc_rest __section(".data");

static void sh_stat_proc(void)
{
	struct task_struct *t;
	int i, j;

	if (system_state < SYSTEM_SCHEDULING) {
		sh_proc_boot++;
		return;
	}
	if (!in_task()) {
		sh_proc_irq++;
		return;
	}
	t = current;
	/* No strncmp: the kernel's is TzD code (24-byte pointer arguments).  */
	for (i = 0; i < SH_NP && sh_proc[i].n; i++) {
		if (sh_proc[i].tgid != t->tgid)
			continue;
		for (j = 0; j < TASK_COMM_LEN - 1; j++)
			if (sh_proc[i].comm[j] != t->comm[j] || !t->comm[j])
				break;
		if (j == TASK_COMM_LEN - 1 || sh_proc[i].comm[j] == t->comm[j]) {
			sh_proc[i].n++;
			return;
		}
	}
	if (i == SH_NP) {
		sh_proc_rest++;
		return;
	}
	sh_proc[i].tgid = t->tgid;
	for (j = 0; j < TASK_COMM_LEN - 1 && t->comm[j]; j++)
		sh_proc[i].comm[j] = t->comm[j];
	sh_proc[i].comm[j] = 0;
	sh_proc[i].n = 1;
}

/* The top processes by leaves (all of them when top is 0), in KiB of
   table (16 KiB a leaf).  */
static void sh_stat_proc_dump(int top)
{
	static unsigned char done[SH_NP] __section(".data");
	unsigned long sum = 0;
	int i, k, m, nn;

	for (nn = 0; nn < SH_NP && sh_proc[nn].n; nn++) {
		done[nn] = 0;
		sum += sh_proc[nn].n;
	}
	kc2d_serial_puts("[kc2d] by process (leaves, KiB): boot ");
	kc2d_serial_dec(sh_proc_boot);
	kc2d_serial_puts(" irq ");
	kc2d_serial_dec(sh_proc_irq);
	kc2d_serial_puts(" tasks ");
	kc2d_serial_dec(sum);
	kc2d_serial_puts(" untracked ");
	kc2d_serial_dec(sh_proc_rest);
	kc2d_serial_puts("\n");
	for (k = 0; k < nn && (!top || k < top); k++) {
		m = -1;
		for (i = 0; i < nn; i++)
			if (!done[i] && (m < 0 || sh_proc[i].n > sh_proc[m].n))
				m = i;
		done[m] = 1;
		kc2d_serial_puts("[kc2d]   pid ");
		kc2d_serial_dec(sh_proc[m].tgid);
		kc2d_serial_puts(" ");
		kc2d_serial_puts(sh_proc[m].comm);
		kc2d_serial_puts(" ");
		kc2d_serial_dec(sh_proc[m].n);
		kc2d_serial_puts(" ");
		kc2d_serial_dec(sh_proc[m].n * (SH_LEAF_BYTES >> 10));
		kc2d_serial_puts("\n");
	}
}

static void sh_stat_leaf(unsigned long a)
{
	static const char *const nm[ST_N] = {
		" direct ", " vmalloc ", " vmemmap ", " image ", " other " };
	int k;

	sh_stat_proc();
	if (a >= __START_KERNEL_map)
		k = ST_IMAGE;
	else if (a >= VMEMMAP_START && a < VMEMMAP_START + (1UL << 40))
		k = ST_VMEMMAP;
	else if (a >= VMALLOC_START && a <= VMALLOC_END)
		k = ST_VMALLOC;
	else if (a >= PAGE_OFFSET && a < PAGE_OFFSET + (1UL << 46))
		k = ST_DIRECT;
	else
		k = ST_OTHER;
	sh_stat[k]++;
	if (k == ST_DIRECT)
		sh_stat_page(a);
	if (k == ST_VMALLOC) {
		if (!sh_vm_lo || a < sh_vm_lo)
			sh_vm_lo = a;
		if (a > sh_vm_hi)
			sh_vm_hi = a;
	}
	if (sh_pool_used < sh_stat_next)
		return;
	sh_stat_next = sh_pool_used + (8UL << 20);
	kc2d_serial_puts("\n[kc2d] pool ");
	kc2d_serial_hex(sh_pool_used);
	kc2d_serial_puts(" leaves:");
	for (k = 0; k < ST_N; k++) {
		kc2d_serial_puts(nm[k]);
		kc2d_serial_hex(sh_stat[k]);
	}
	kc2d_serial_puts(" vm ");
	kc2d_serial_hex(sh_vm_lo);
	kc2d_serial_puts("..");
	kc2d_serial_hex(sh_vm_hi);
	kc2d_serial_puts("\n[kc2d] direct: slab ");
	kc2d_serial_hex(sh_pg_slab);
	kc2d_serial_puts(" pgtable ");
	kc2d_serial_hex(sh_pg_table);
	kc2d_serial_puts(" other ");
	kc2d_serial_hex(sh_pg_other);
	kc2d_serial_puts("\n");
	for (k = 0; k < SH_NC; k++) {
		if (!sh_cache[k])
			break;
		kc2d_serial_puts("[kc2d]   ");
		kc2d_serial_puts(sh_cache_nm[k]);
		kc2d_serial_puts(" ");
		kc2d_serial_hex(sh_cache_n[k]);
		kc2d_serial_puts("\n");
	}
	sh_stat_proc_dump(16);
}

/* Entry for slot, creating tables as needed (interrupts off).  */
static tzd_sh_ent *sh_get(const void *slot)
{
	unsigned long a = sh_index_check(slot);
	void ***p1;
	void **p, **q;
	tzd_sh_ent *leaf;

	sh_ready();
	leaf = sh_cached(a);
	if (leaf)
		return &leaf[SH_IS(a)];
	p1 = &sh_top[SH_I1(a)];

	if (!*p1)
		*p1 = sh_alloc(PAGE_SIZE);
	p = &(*p1)[SH_I2(a)];
	if (!*p)
		*p = sh_alloc(PAGE_SIZE);
	q = &((void **)*p)[SH_I3(a)];
	if (!*q)
		*q = sh_alloc(PAGE_SIZE);
	p = &((void **)*q)[SH_I4(a)];
	if (!*p) {
		leaf = sh_alloc(SH_LEAF_BYTES);
		sh_leaf_pg[((char *)leaf - sh_pool) >> PAGE_SHIFT] = a >> PAGE_SHIFT;
		*p = leaf;
		sh_stat_leaf(a);
	}
	WRITE_ONCE(sh_lc[SH_LC_H(a >> PAGE_SHIFT)], *p);
	return &((tzd_sh_ent *)*p)[SH_IS(a)];
}

static tzd_ptr tzd_null(void)
{
	tzd_ptr p = { NULL, NULL, 0 };
	return p;
}

/* Bounds while running from the identity mapping (see the top).  */
static tzd_ptr kc2d_early(char *v)
{
	tzd_ptr p = { v, NULL, 0 };

	if (v) {
		p.base = (char *)PAGE_SIZE;
		p.size = (1UL << 47) - PAGE_SIZE;
	}
	return p;
}

tzd_ptr tzd_from_native(const void *a);

tzd_ptr tzd_sh_load(const void *slot)
{
	char *v = *(char *const *)slot;
	tzd_sh_ent *e;
	tzd_ptr p;

	if (kc2d_identity())
		return kc2d_early(v);
	sh_ready();
	e = sh_find(slot);
	if (e && e->live && e->addr == v) {
		p.addr = e->addr;
		p.base = e->base;
		p.size = e->size;
		return p;
	}
	if (!v)
		return tzd_null();
	/* No record of this value: the slot was written as an integer (lib/
	   sort.c swaps elements as u64, asm writes per-cpu pointers, a
	   struct copied as words).  As for any integer that becomes a
	   pointer in kernel mode: the bounds of the region it lies in, no
	   bounds outside every region (要確認, task #42).  */
	return tzd_from_native(v);
}

static void sh_record(const void *slot, tzd_ptr v)
{
	unsigned long flags;
	tzd_sh_ent *e;

	if (!v.addr && !v.base) {
		e = sh_find(slot);
		if (e)
			e->live = 0;
		return;
	}
	flags = arch_local_irq_save();
	e = sh_get(slot);
	e->addr = v.addr;
	e->base = v.base;
	e->size = v.size;
	e->live = 1;
	arch_local_irq_restore(flags);
}

void tzd_sh_store(void *slot, tzd_ptr v)
{
	sh_index_check(slot);
	*(char **)slot = v.addr;
	if (kc2d_identity())
		return;
	sh_ready();
	sh_record(slot, v);
}

void tzd_sh_record(const void *slot, tzd_ptr v)
{
	if ((unsigned long)slot & 7)
		return;
	if (kc2d_identity())
		return;
	sh_ready();
	sh_record(slot, v);
}

int tzd_sh_match(const void *slot)
{
	tzd_sh_ent *e;

	if ((unsigned long)slot & 7 || kc2d_identity())
		return 0;
	sh_ready();
	e = sh_find(slot);
	return e && e->live && e->addr == *(char *const *)slot;
}

void tzd_sh_clear(void *p, unsigned long n)
{
	unsigned long a, end;

	if (!n || kc2d_identity())
		return;
	a = (unsigned long)p & ~7UL;
	end = (unsigned long)p + n;
	while (a < end) {
		tzd_sh_ent *e = sh_find((void *)a);
		unsigned long stop = (a & PAGE_MASK) + PAGE_SIZE;

		/* One lookup per page: its entries are one array.  A page
		   with no leaf has nothing to clear.  */
		if (e) {
			if (stop > end)
				stop = end;
			for (; a < stop; a += 8, e++)
				e->live = 0;
		} else {
			a = stop;
		}
	}
}

/* Release: the bytes are overwritten once with a fixed meaningless value,
   the byte 0xa5 (TK 2026-11-17: the two stages used until then -- zero,
   then other bytes -- added nothing; as a word the value is not zero,
   not a small integer and not a canonical address), and the bounds
   entries are dropped.  Whole words where the range allows.  */
#define SH_WIPE_BYTE	0xa5
#define SH_WIPE_WORD	0xa5a5a5a5a5a5a5a5UL
static __always_inline void sh_wipe_bytes(void *p, unsigned long n)
{
	volatile unsigned char *b = p;
	unsigned long i;

	{
		/* A wipe stays inside its caller's frame: reaching a saved
		   frame pointer and return address on the frame chain means
		   a wrong address or size (debug check, task #42).  Frames
		   go up the stack, so the walk ends at the first one that
		   lies above the range.  */
		unsigned long *fp = __builtin_frame_address(0);
		int k;

		for (k = 0; k < 32 && fp; k++) {
			unsigned long *up;

			if ((char *)fp >= (char *)p + n)
				break;
			up = (unsigned long *)fp[0];
			if ((char *)p < (char *)(fp + 2)) {
				kc2d_serial_puts("\n[kc2d] wipe over a frame: p ");
				kc2d_serial_hex((unsigned long)p);
				kc2d_serial_puts(" n ");
				kc2d_serial_hex(n);
				kc2d_serial_puts(" frame ");
				kc2d_serial_hex((unsigned long)fp);
				kc2d_serial_puts(" ret ");
				kc2d_serial_hex(fp[1]);
				kc2d_fail("tzd: wipe reaches a saved return address\n");
			}
			if (up <= fp || (char *)up - (char *)fp > 65536)
				break;
			fp = up;
		}
	}
	if (!n)
		return;
	for (i = 0; i < n && (((unsigned long)p + i) & 7); i++)
		b[i] = SH_WIPE_BYTE;
	for (; i + 8 <= n; i += 8)
		*(volatile unsigned long *)((char *)p + i) = SH_WIPE_WORD;
	for (; i < n; i++)
		b[i] = SH_WIPE_BYTE;
	asm volatile("" : : "r"(p) : "memory");
}

static void kc2d_grp_wipe(const char *p, unsigned long n, const void *frame,
			  unsigned long cfp);
/* The ledger of the members' reach (task #143; below): its entries at
   one time, and the most it takes (2^KC2D_REACH_BITS slots hold twice
   that).  */
#ifndef KC2D_REACH_LIMIT
#define KC2D_REACH_LIMIT	163840UL
#endif
#ifndef KC2D_REACH_BITS
#define KC2D_REACH_BITS		19
#endif
static unsigned long rc_n;
static void rc_purge(const char *p, unsigned long n);
void tzd_sh_wipe(void *p, unsigned long n)
{
	kc2d_grp_wipe(p, n, (char *)__builtin_frame_address(0) + 16,
		      kc2d_caller_fp());
	sh_wipe_bytes(p, n);
	tzd_sh_clear(p, n);
	/* The memory ends: so does the reach of the members in it.  */
	if (n && !kc2d_identity() && unlikely(READ_ONCE(rc_n)))
		rc_purge(p, n);
}

/* The bytes only: for memory that cannot have bounds entries (cc1tzd's
   late pass, a variable without pointers whose address is never taken).  */
void tzd_sh_wipe_data(void *p, unsigned long n)
{
	sh_wipe_bytes(p, n);
}

/* `#pragma tzd stack_reader` (task #72): the stack unwinder reads the
   stack word by word through addresses that have no bounds (the frame
   pointer chain starts at __builtin_frame_address, which cc1tzd makes
   unreadable).  Inside the named functions cc1tzd reads a word through
   tzd_stack_view (address, base, size):
   - inside the pointer's own bounds: the address itself;
   - outside them, 8-byte aligned and inside a kernel stack of the
     running task (its task stack, this CPU's hardirq stack, the
     exception stacks): the word is copied into a small ring and the
     copy's address returned -- a read sees the value, a store never
     reaches the stack;
   - an address in the ring itself (READ_ONCE takes the address again);
   - anything else: the bounds trap, as everywhere.
   Another task's stack is not accepted (no cheap way to tell that an
   address is one): printing all tasks' stacks stays a trap.  */
#define SH_VIEW_N	32
static unsigned long sh_view[SH_VIEW_N] __section(".data");
static unsigned int sh_view_i __section(".data");

static bool sh_on_stack(unsigned long a)
{
	unsigned long lo;

	if (a & 7)
		return false;
	lo = (unsigned long)task_stack_page(current);
	if (a - lo < THREAD_SIZE)
		return true;
	lo = (unsigned long)__this_cpu_read(pcpu_hot.hardirq_stack_ptr) + 8
	     - IRQ_STACK_SIZE;
	if (a - lo < IRQ_STACK_SIZE)
		return true;
	lo = (unsigned long)__this_cpu_read(cea_exception_stacks);
	if (lo && a - lo < sizeof(struct cea_exception_stacks))
		return true;
	return false;
}

void *tzd_stack_view(const void *a, const void *b, unsigned long s)
{
	unsigned long ua = (unsigned long)a, ub = (unsigned long)b;
	unsigned long *slot;

	if (b && s >= 8 && ua - ub <= s - 8)
		return (void *)a;
	if (!kc2d_identity()) {
		if (ua - (unsigned long)sh_view < sizeof sh_view && !(ua & 7))
			return (void *)a;
		if (sh_on_stack(ua)) {
			slot = &sh_view[sh_view_i++ % SH_VIEW_N];
			*slot = *(const unsigned long *)a;
			return slot;
		}
	}
	tzd_trap_bounds("stack_reader: tzd: out-of-bounds pointer access\n",
			a, b, s, 8);
}

void tzd_sh_copy(void *dst, const void *src, unsigned long n)
{
	unsigned long d = (unsigned long)dst, s = (unsigned long)src, i;
	unsigned long lead, cnt;

	if (!n || d == s || kc2d_identity())
		return;
	if ((d ^ s) & 7) {
		tzd_sh_clear(dst, n);
		return;
	}
	lead = (8 - (d & 7)) & 7;
	cnt = n > lead ? (n - lead) / 8 : 0;
	if (lead)
		tzd_sh_clear(dst, lead < n ? lead : n);
	if (n > lead + cnt * 8)
		tzd_sh_clear((char *)dst + lead + cnt * 8, n - lead - cnt * 8);
	d += lead;
	s += lead;
	for (i = 0; i < cnt; i++) {
		unsigned long k = d < s ? i : cnt - 1 - i;
		tzd_sh_ent *se = sh_find((void *)(s + k * 8));

		if (se && se->live) {
			unsigned long flags = arch_local_irq_save();

			*sh_get((void *)(d + k * 8)) = *se;
			arch_local_irq_restore(flags);
		} else {
			tzd_sh_clear((void *)(d + k * 8), 8);
		}
	}
}

/* Static initializers: every unit's tzd_shinit table lists {slot, base,
   size} for the pointers in its initialized data.  Registered on the
   first table access after the switch to the kernel mapping.  */
struct tzd_sh_init {
	char *slot;
	char *base;
	unsigned long size;
};
extern const struct tzd_sh_init __start_tzd_shinit[] __attribute__((weak));
extern const struct tzd_sh_init __stop_tzd_shinit[] __attribute__((weak));

void tzd_sh_init_static(void)
{
	const struct tzd_sh_init *t = __start_tzd_shinit;

	if (!t)
		return;
	for (; t < __stop_tzd_shinit; t++) {
		tzd_ptr v;

		char *slot = t->slot;

		if (!slot)
			continue;
#ifdef CONFIG_SMP
		/* A per-CPU variable's slot is an offset into the per-CPU image
		   (linked at 0); its initial value is in the template at
		   __per_cpu_load, which setup_per_cpu_areas copies with its shadow.  */
		if ((unsigned long)slot < __START_KERNEL_map) {
			if ((unsigned long)slot >= (unsigned long)(__per_cpu_end - __per_cpu_start))
				kc2d_fail("tzd: shinit slot outside the per-CPU image (kc2d)\n");
			slot = __per_cpu_load + (unsigned long)slot;
		}
#endif
		v.addr = *(char **)slot;
		v.base = t->base;
		v.size = t->size;
		if (v.size >> 63)
			v.size = *(const unsigned long *)(v.size - (1UL << 63));
		tzd_sh_record(slot, v);
	}
}

/* ------------------------------------------------------ raw addresses */

/* Bounds for raw address a (an integer, an asm output, a native function's
   pointer): the memory region it lies in, or none (any access traps).  Coarse on purpose for the first
   boot (whole regions); slab objects and folios come next (task #42).  */
tzd_ptr tzd_from_native(const void *a)
{
	unsigned long v = (unsigned long)a;
	unsigned long lo, hi;
	tzd_ptr p = { (char *)a, NULL, 0 };

	if (!v)
		return p;
	if (kc2d_identity())
		return kc2d_early((char *)a);
	if (v >= (unsigned long)_text && v < (unsigned long)_end) {
		lo = (unsigned long)_text;
		hi = (unsigned long)_end;
	} else if (v >= PAGE_OFFSET && v < PAGE_OFFSET + (max_pfn ? max_pfn << PAGE_SHIFT : 1UL << MAX_PHYSMEM_BITS)) {
		lo = PAGE_OFFSET;
		hi = PAGE_OFFSET + (max_pfn ? max_pfn << PAGE_SHIFT : 1UL << MAX_PHYSMEM_BITS);
	} else if (v >= VMALLOC_START && v <= VMALLOC_END) {
		lo = VMALLOC_START;
		hi = VMALLOC_END + 1;
	} else if (v >= VMEMMAP_START && v < VMEMMAP_START + (1UL << (MAX_PHYSMEM_BITS - PAGE_SHIFT)) * sizeof(struct page)) {
		lo = VMEMMAP_START;
		hi = VMEMMAP_START + (1UL << (MAX_PHYSMEM_BITS - PAGE_SHIFT)) * sizeof(struct page);
	} else if (v >= CPU_ENTRY_AREA_BASE && v < CPU_ENTRY_AREA_BASE + CPU_ENTRY_AREA_MAP_SIZE) {
		lo = CPU_ENTRY_AREA_BASE;
		hi = CPU_ENTRY_AREA_BASE + CPU_ENTRY_AREA_MAP_SIZE;
	} else if (v >= FIXADDR_TOT_START && v < FIXADDR_TOP) {
		/* Including the boot-time slots (early_memremap's FIX_BTMAP).  */
		lo = FIXADDR_TOT_START;
		hi = FIXADDR_TOP;
	} else if (v >= __START_KERNEL_map && v < (unsigned long)MODULES_END) {
		/* Kernel mapping outside the image (modules area).  */
		lo = __START_KERNEL_map;
		hi = MODULES_END;
	} else if (v < TASK_SIZE_MAX) {
		/* User address (__user): only reached through uaccess.  */
		lo = PAGE_SIZE;
		hi = TASK_SIZE_MAX;
		if (v < lo)
			return p;	/* near-null: no bounds */
	} else {
		/* In no region (ERR_PTR values, poison): no bounds, so it
		   traps when used, not when made.  */
		return p;
	}
	p.base = (char *)lo;
	p.size = hi - lo;
	return p;
}

/* -------------------------------------------------------------- groups
   (tasks #139 to #141; the user-space runtime: libc2d names.c, group.c)

   A group names who may write its memory: `writer=` names always,
   `onetime=` names only while a function that holds the group calls
   them, for that one call.  A name is an id -- the address of the one
   copy of its text in the kernel; a function is its address.

   cc1tzd leaves
     tzd_nm   { name, function, how, where }   the function has the name
     tzd_gl   { group, name, kind }            the group lists the name
     tzd_mem  { memory, group, 0 }             the memory belongs to the
                                               group (`// @tzd memory=`)
     tzd_grpd { address, group, size }         a variable of the group
   The lists come from one unit (`// @tzd unit=groups`).

   What a group owns here is found from the address written: a variable
   in section tzd_grp, or a page whose owner the kernel's own records
   name.  "pagecache": a page that holds the contents of a file (a folio
   with a file's mapping; tmpfs too).  Not anonymous memory, not a slab,
   not a page table.

   Who called (the permission of a onetime function): a function that a
   group names says so before each of its calls (tzd_grant_set) and the
   callee takes it at its start (tzd_grant_take), as in user space.  The
   calls being made are kept per stack: at the far end of a task's stack
   while the code runs on it (a new stack is zeroed), per CPU on any
   other stack (interrupts, exceptions).  */

struct tzd_who {
	const void *fn;
	const char *name;
	const struct tzd_who *by;
};
struct kc2d_nm { const char *name; const void *fn; unsigned long how; const char *where; };
struct kc2d_gl { const char *group; const char *name; unsigned long kind; };
struct kc2d_mem { const char *memory; const char *group; unsigned long z; };
struct kc2d_grpd { const char *addr; const char *gid; unsigned long size; };

extern const struct kc2d_nm __start_tzd_nm[] __attribute__((weak));
extern const struct kc2d_nm __stop_tzd_nm[] __attribute__((weak));
extern const struct kc2d_gl __start_tzd_gl[] __attribute__((weak));
extern const struct kc2d_gl __stop_tzd_gl[] __attribute__((weak));
extern const struct kc2d_mem __start_tzd_mem[] __attribute__((weak));
extern const struct kc2d_mem __stop_tzd_mem[] __attribute__((weak));
extern const struct kc2d_grpd __start_tzd_grpd[] __attribute__((weak));
extern const struct kc2d_grpd __stop_tzd_grpd[] __attribute__((weak));

/* Not zero once the tables are joined and a group exists: cc1tzd's code
   tests it before it calls tzd_grp_store, tzd_grant_set, tzd_grant_take.  */
unsigned long tzd_reach_on __ro_after_init;
extern int tzd_groups_unit_mark;

#define K_WRITER	1
#define K_ONETIME	2
/* A function of a header is one function per unit that uses it.  */
#define GP_N		65536
struct kc2d_pair {
	const char *group;	/* NULL: free */
	const void *fn;
	unsigned long kind;
};
/* Joined once at the start, then read only: the kernel write-protects
   them with its own read-only data.  */
static struct kc2d_pair gp_tab[GP_N] __ro_after_init;
static unsigned long gp_cnt __ro_after_init;

/* The variables with a group (task #142), sorted by address.  They
   stay in the sections the kernel gave them; cc1tzd lists them in
   section tzd_grpd.  */
#define GV_N		1024
struct kc2d_gv {
	unsigned long lo, hi;
	const char *gid;
};
static struct kc2d_gv gv_tab[GV_N] __ro_after_init;
static unsigned long gv_cnt __ro_after_init;

/* The first variable with a byte in [LO, HI), or NULL.  */
static const struct kc2d_gv *gv_find(unsigned long lo, unsigned long hi)
{
	unsigned long a = 0, b = gv_cnt;

	if (!b || hi <= gv_tab[0].lo || lo >= gv_tab[b - 1].hi)
		return NULL;
	while (a < b) {
		unsigned long m = a + (b - a) / 2;

		if (gv_tab[m].hi <= lo)
			a = m + 1;
		else
			b = m;
	}
	return a < gv_cnt && gv_tab[a].lo < hi ? &gv_tab[a] : NULL;
}

/* The slab caches with a group (task #142): `memory=slab:NAME`, all of
   each object or the bytes [lo, hi) of each (`fields=`).  */
#define GS_N		64
struct kc2d_gslab {
	const struct kmem_cache *cache;
	unsigned long lo, hi;	/* in the object; hi 0: all of it */
	const char *gid;
};
static struct kc2d_gslab gs_tab[GS_N] __ro_after_init;
static unsigned long gs_cnt __ro_after_init;

/* The first entry of gs_tab from FROM on that owns a byte of [LO, HI)
   in the slab of FOLIO; *AT is the first such byte.  */
static const struct kc2d_gslab *gs_find(const struct folio *folio,
					unsigned long lo, unsigned long hi,
					unsigned long from, unsigned long *at)
{
	const struct slab *slab = (const struct slab *)folio;
	const struct kmem_cache *s = READ_ONCE(slab->slab_cache);
	unsigned long i;

	for (i = from; i < gs_cnt; i++) {
		const struct kc2d_gslab *e = &gs_tab[i];
		unsigned long base, size, k, k1, elo, ehi;

		if (e->cache != s)
			continue;
		base = (unsigned long)folio_address(folio) + s->red_left_pad;
		size = s->size;
		if (hi <= base || !size)
			continue;
		if (lo < base)
			lo = base;
		elo = e->lo;
		ehi = e->hi ? e->hi : s->object_size;
		k = (lo - base) / size;
		k1 = (hi - 1 - base) / size;
		for (; k <= k1; k++) {
			unsigned long a = base + k * size + elo;
			unsigned long b = base + k * size + ehi;

			if (a < hi && b > lo) {
				*at = a > lo ? a : lo;
				return e;
			}
		}
	}
	return NULL;
}
static const char *gid_pagecache __ro_after_init;
/* The group of the page tables of processes (task #142): the pages
   the kernel marks as page tables (the tables below the top one of a
   process; the kernel's own tables carry no mark).  */
static const char *gid_pagetable __ro_after_init;

static unsigned long gp_hash(const void *a, const void *b)
{
	unsigned long x = (unsigned long)a * 0x9E3779B97F4A7C15ul;

	x ^= (unsigned long)b + 0x7F4A7C15ul + (x << 6) + (x >> 2);
	return (x * 0xC2B2AE3D27D4EB4Ful >> 17) & (GP_N - 1);
}

static void gp_add(const char *group, const void *fn, unsigned long kind)
{
	unsigned long i = gp_hash(group, fn);

	for (; gp_tab[i].group; i = (i + 1) & (GP_N - 1))
		if (gp_tab[i].group == group && gp_tab[i].fn == fn) {
			gp_tab[i].kind |= kind;
			return;
		}
	if (gp_cnt * 2 >= GP_N)
		tzd_trap("kc2d: the table of groups is full\n");
	gp_tab[i].group = group;
	gp_tab[i].fn = fn;
	gp_tab[i].kind = kind;
	gp_cnt++;
}

static unsigned long gp_kind(const char *group, const void *fn)
{
	unsigned long i;

	if (!fn || !group)
		return 0;
	for (i = gp_hash(group, fn); gp_tab[i].group; i = (i + 1) & (GP_N - 1))
		if (gp_tab[i].group == group && gp_tab[i].fn == fn)
			return gp_tab[i].kind;
	return 0;
}

static void __noreturn gp_two_functions(const char *name)
{
	kc2d_serial_puts("\n[kc2d] the name ");
	kc2d_serial_puts(name);
	tzd_trap(" in a writer= or onetime= list is not unique: it is the name "
		 "of more than one function, or a group name and the name of a "
		 "function that was not given it.  Give the functions their own "
		 "group names (// @tzd group=NAME on the function) and list "
		 "those\n");
}

static int gp_streq(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}

/* The part of a slab cache a group owns (`memory=slab:NAME`): looked up
   by the cache's name.  0: no cache of that name yet; with FINAL that
   stops the kernel, as a cache merged with another does (its slabs
   hold objects of other types too), and fields that end after the
   object.  */
static const struct kc2d_mem *gs_pend[GS_N] __initdata;
static unsigned long gs_pend_cnt __initdata;
static int __init gs_resolve(const struct kc2d_mem *r, int final)
{
	const struct kmem_cache *c, *found = NULL;

	list_for_each_entry(c, &slab_caches, list)
		if (c->name && gp_streq(c->name, r->memory + 5))
			found = c;
	if (!found) {
		if (!final)
			return 0;
		kc2d_serial_puts("\n[kc2d] memory ");
		kc2d_serial_puts(r->memory);
		tzd_trap(": no slab cache of that name by the end of the "
			 "initcalls of the devices, or it was merged into "
			 "another (slab_nomerge)\n");
	}
	if (found->refcount != 1) {
		kc2d_serial_puts("\n[kc2d] memory ");
		kc2d_serial_puts(r->memory);
		tzd_trap(": the cache is shared with objects of another "
			 "type (slab_nomerge)\n");
	}
	if ((r->z >> 32) > found->object_size) {
		kc2d_serial_puts("\n[kc2d] memory ");
		kc2d_serial_puts(r->memory);
		tzd_trap(": the fields end after the object\n");
	}
	if (gs_cnt == GS_N)
		tzd_trap("kc2d: the table of the slab caches with a group "
			 "is full\n");
	gs_tab[gs_cnt].cache = found;
	gs_tab[gs_cnt].lo = r->z & 0xffffffffUL;
	gs_tab[gs_cnt].hi = r->z >> 32;
	gs_tab[gs_cnt].gid = r->group;
	/* The entry is whole before a reader can see it.  */
	barrier();
	WRITE_ONCE(gs_cnt, gs_cnt + 1);
	return 1;
}

/* The caches an initcall makes (the sockets' inodes, a file system's):
   looked for at the end of each level of initcalls; one still missing
   at the end of the devices' level stops the kernel.  Until its level
   has ended, the objects of such a cache are not guarded: only the
   kernel's start-up code runs then.  */
static void __init gs_later(int final)
{
	unsigned long i, k = 0;

	for (i = 0; i < gs_pend_cnt; i++)
		if (!gs_resolve(gs_pend[i], final))
			gs_pend[k++] = gs_pend[i];
	gs_pend_cnt = k;
}
static int __init gs_later_some(void)
{
	gs_later(0);
	return 0;
}
static int __init gs_later_last(void)
{
	gs_later(1);
	return 0;
}
core_initcall_sync(gs_later_some);
postcore_initcall_sync(gs_later_some);
arch_initcall_sync(gs_later_some);
subsys_initcall_sync(gs_later_some);
fs_initcall_sync(gs_later_some);
device_initcall_sync(gs_later_last);

/* The join, once, before the first user of a group runs (early
   initcall: one CPU).  A listed name that is a function's own name names
   one function in the whole kernel.  */
static int __init kc2d_groups_init(void)
{
	const struct kc2d_nm *n, *m, *n0 = __start_tzd_nm, *n1 = __stop_tzd_nm;
	const struct kc2d_gl *g, *g0 = __start_tzd_gl, *g1 = __stop_tzd_gl;
	const struct kc2d_mem *r;
	unsigned long names = 0, lists = 0;

	/* The unit with the lists (tzd_groups.c) is part of the kernel.  */
	if (!tzd_groups_unit_mark)
		return 0;
	if (!g0 || g0 >= g1)
		return 0;
	if (!n0)
		n0 = n1 = NULL;
	for (g = g0; g < g1; g++) {
		const struct kc2d_nm *own = NULL;
		int given = 0, own_given = 0;

		if (!g->group || !g->name)
			continue;
		lists++;
		for (n = n0; n < n1; n++) {
			if (n->name != g->name || !n->fn)
				continue;
			if (n->how == 1) {
				/* One definition compiled in several units (a
				   function in a header) is one function.  */
				if (own && own->fn != n->fn && own->where != n->where)
					gp_two_functions(g->name);
				own = n;
			} else
				given = 1;
		}
		if (own && given) {
			for (m = n0; m < n1; m++)
				if (m->name == g->name && m->how == 2 && m->fn == own->fn)
					own_given = 1;
			if (!own_given)
				gp_two_functions(g->name);
		}
	}
	/* A group name given to a function: the function is a writer of the
	   group of that name.  */
	for (n = n0; n < n1; n++)
		if (n->name && n->fn) {
			names++;
			if (n->how == 2)
				gp_add(n->name, n->fn, K_WRITER);
		}
	for (g = g0; g < g1; g++) {
		if (!g->group || !g->name)
			continue;
		for (n = n0; n < n1; n++)
			if (n->name == g->name && n->fn)
				gp_add(g->group, n->fn, g->kind);
	}
	/* The memory the groups own.  A name this runtime does not know
	   would leave its group without effect: stop.  */
	if (__start_tzd_mem)
		for (r = __start_tzd_mem; r < __stop_tzd_mem; r++) {
			if (!r->memory || !r->group)
				continue;
			if (gp_streq(r->memory, "pagecache"))
				gid_pagecache = r->group;
			else if (gp_streq(r->memory, "pagetable"))
				gid_pagetable = r->group;
			else if (r->memory[0] == 's' && r->memory[1] == 'l' &&
				 r->memory[2] == 'a' && r->memory[3] == 'b' &&
				 r->memory[4] == ':') {
				/* The cache of that name, if it exists by
				   now (the caches of the start of the
				   kernel); one made by an initcall is
				   looked for again later (gs_later).  */
				if (!gs_resolve(r, 0)) {
					if (gs_pend_cnt == GS_N)
						tzd_trap("kc2d: the table of the slab "
							 "caches with a group is full\n");
					gs_pend[gs_pend_cnt++] = r;
				}
			} else {
				kc2d_serial_puts("\n[kc2d] memory ");
				kc2d_serial_puts(r->memory);
				tzd_trap(": the kernel runtime knows no memory of "
					 "that name (// @tzd memory=)\n");
			}
		}
	/* The variables the groups own, by address.  */
	if (__start_tzd_grpd) {
		const struct kc2d_grpd *d;
		unsigned long i;

		for (d = __start_tzd_grpd; d < __stop_tzd_grpd; d++) {
			unsigned long lo = (unsigned long)d->addr;

			if (!d->addr || !d->gid || !d->size)
				continue;
			for (i = gv_cnt; i > 0 && gv_tab[i - 1].lo > lo; i--)
				;
			/* One variable listed twice (a weak definition
			   and the strong one are one address).  */
			if (i > 0 && gv_tab[i - 1].lo == lo &&
			    gv_tab[i - 1].hi == lo + d->size &&
			    gv_tab[i - 1].gid == d->gid)
				continue;
			if (gv_cnt == GV_N)
				tzd_trap("kc2d: the table of the variables "
					 "with a group is full\n");
			{
				unsigned long k;

				for (k = gv_cnt; k > i; k--) {
					gv_tab[k].lo = gv_tab[k - 1].lo;
					gv_tab[k].hi = gv_tab[k - 1].hi;
					gv_tab[k].gid = gv_tab[k - 1].gid;
				}
			}
			gv_tab[i].lo = lo;
			gv_tab[i].hi = lo + d->size;
			gv_tab[i].gid = d->gid;
			gv_cnt++;
		}
		for (i = 1; i < gv_cnt; i++)
			if (gv_tab[i].lo < gv_tab[i - 1].hi)
				tzd_trap("kc2d: two variables with a group "
					 "share bytes\n");
	}
	/* On the console of this runtime: the kernel's printk takes its
	   arguments the way cc1tzd passes them, not the way this file does.  */
	kc2d_serial_puts("[kc2d] groups: ");
	kc2d_serial_dec(lists);
	kc2d_serial_puts(" names in the lists, ");
	kc2d_serial_dec(names);
	kc2d_serial_puts(" names of functions, ");
	kc2d_serial_dec(gp_cnt);
	kc2d_serial_puts(" (group, function) pairs");
	if (gid_pagecache)
		kc2d_serial_puts("; the page cache has a group");
	if (gid_pagetable)
		kc2d_serial_puts("; the page tables of processes have a group");
	if (gv_cnt) {
		kc2d_serial_puts("; ");
		kc2d_serial_dec(gv_cnt);
		kc2d_serial_puts(" variables have a group");
	}
	if (gs_cnt) {
		kc2d_serial_puts("; ");
		kc2d_serial_dec(gs_cnt);
		kc2d_serial_puts(" parts of slab caches have a group");
	}
	kc2d_serial_puts("; the reach of members is kept in a ledger of at most ");
	kc2d_serial_dec(KC2D_REACH_LIMIT);
	kc2d_serial_puts(" entries");
	kc2d_serial_puts("\n");
	WRITE_ONCE(tzd_reach_on, 1);
	return 0;
}
early_initcall(kc2d_groups_init);

/* The check of the groups from inside the kernel (tzd_selftest.c,
   compiled by cc1tzd; `tzd_selftest=N` on the command line) is part of
   every kernel: this reference brings the unit in.  */
extern int tzd_selftest_unit_mark;
const int *const kc2d_units[] __used = {
	&tzd_groups_unit_mark, &tzd_selftest_unit_mark,
};

/* No chain of calls is that deep with every function onetime.  */
#define GP_DEPTH_MAX	4096

int tzd_holds(const char *gid, const struct tzd_who *who)
{
	unsigned long d;

	for (d = 0; who && d < GP_DEPTH_MAX; who = who->by, d++) {
		unsigned long k = gp_kind(gid, who->fn);

		if (k & K_WRITER)
			return 1;
		if (!(k & K_ONETIME))
			return 0;
	}
	return 0;
}

static void gp_put_list(const char *gid, unsigned long kind)
{
	const struct kc2d_gl *g;
	int any = 0;

	if (!__start_tzd_gl)
		return;
	for (g = __start_tzd_gl; g < __stop_tzd_gl; g++) {
		if (g->group != gid || g->kind != kind || !g->name)
			continue;
		kc2d_serial_puts(any ? "," : (kind == K_WRITER ? " writer=" : " onetime="));
		kc2d_serial_puts(g->name);
		any = 1;
	}
}

static void gp_put_names(const void *fn)
{
	const struct kc2d_nm *n;
	int any = 0;

	if (!fn || !__start_tzd_nm)
		return;
	for (n = __start_tzd_nm; n < __stop_tzd_nm; n++) {
		if (n->fn != fn || !n->name)
			continue;
		kc2d_serial_puts(any ? "," : " [its names: ");
		kc2d_serial_puts(n->name);
		any = 1;
	}
	if (any)
		kc2d_serial_puts("]");
}

/* Why WHO does not hold GID, for the message of a stop.  */
static void gp_explain(const char *gid, const struct tzd_who *who)
{
	unsigned long d;

	kc2d_serial_puts(" by ");
	if (!who)
		kc2d_serial_puts("a part of the runtime, which acts for no function");
	else
		for (d = 0; ; d++) {
			kc2d_serial_puts(who->name ? who->name : "a function");
			if (!(gp_kind(gid, who->fn) & K_ONETIME)) {
				gp_put_names(who->fn);
				kc2d_serial_puts(", which is not named by group ");
				kc2d_serial_puts(gid);
				break;
			}
			kc2d_serial_puts(" (onetime)");
			if (!who->by || d >= GP_DEPTH_MAX) {
				kc2d_serial_puts(", not called by a function that holds group ");
				kc2d_serial_puts(gid);
				break;
			}
			kc2d_serial_puts(", called by ");
			who = who->by;
		}
	kc2d_serial_puts(" (");
	kc2d_serial_puts(gid);
	kc2d_serial_puts(":");
	gp_put_list(gid, K_WRITER);
	gp_put_list(gid, K_ONETIME);
	kc2d_serial_puts(")\n");
}

/* ---- the calls being made, per stack ---- */

#define NG	8
/* The arguments passed on the stack lie between the caller's stack
   pointer when it says so and the callee's frame; a call that passes
   more than this in memory gives its callee nothing.  */
#define GAP	512
#define GS_MAGIC	0x747a646772616e74UL	/* "tzdgrant" */
struct kc2d_grant {
	const void *target;
	const struct tzd_who *me;
	unsigned long sp;	/* the caller's stack pointer then */
	unsigned long cfa;	/* the caller's frame */
	unsigned long fp;	/* the caller's frame pointer */
	const void *fn;		/* the function in that frame (me->fn) */
};
struct kc2d_gslot {
	unsigned long magic;
	unsigned long busy;	/* being changed (an interrupt waits out) */
	unsigned long n;
	struct kc2d_grant g[NG];	/* by falling stack pointer */
};
static struct kc2d_gslot gs_cpu[NR_CPUS];

/* The record of the calls of the stack that holds address SP: a task's
   stack keeps it right above its end mark, where only a stack about to
   overflow reaches.  Null: no record here (nothing is said or taken:
   the callee holds nothing).  */
static struct kc2d_gslot *gs_slot(unsigned long sp)
{
	unsigned long base = (unsigned long)task_stack_page(current);
	struct kc2d_gslot *s;

	if (base && sp - base < THREAD_SIZE) {
		s = (struct kc2d_gslot *)(base + 64);
		if (sp - base < 4096)
			return NULL;	/* the stack is all but full */
	} else
		s = &gs_cpu[raw_smp_processor_id()];
	if (s->magic != GS_MAGIC) {
		s->n = 0;
		s->busy = 0;
		s->magic = GS_MAGIC;
	}
	return s;
}

noinline void tzd_grant_set(const void *target, const struct tzd_who *me,
			    const void *frame)
{
	/* This function's frame starts at its caller's stack pointer.  */
	unsigned long sp = (unsigned long)__builtin_frame_address(0) + 16;
	struct kc2d_gslot *s = gs_slot(sp);
	unsigned long n, i;

	if (!s || s->busy)
		return;
	s->busy = 1;
	n = s->n;
	if (n > NG)
		n = 0;
	/* What was said at or below this stack pointer is over; so is what
	   was said on another stack (the per-CPU record).  */
	while (n && (s->g[n - 1].sp <= sp || s->g[n - 1].sp - sp > THREAD_SIZE))
		n--;
	if (n == NG) {
		for (i = 1; i < NG; i++)
			s->g[i - 1] = s->g[i];
		n--;
	}
	s->g[n].target = target;
	s->g[n].me = me;
	s->g[n].sp = sp;
	s->g[n].cfa = (unsigned long)frame;
	/* The frame the call is made from: this function's caller.  */
	s->g[n].fp = *(const unsigned long *)__builtin_frame_address(0);
	s->g[n].fn = me ? me->fn : NULL;
	s->n = n + 1;
	s->busy = 0;
}

/* What was said for the call of FN that runs now, or NULL.  FRAME: the
   frame of the code that takes.  FP_SAME: the frame pointer of that
   code; FP_CALLER: the frame pointer of the function that called it.

   What a function says before a call stays in the record when the
   callee does not take it (the functions of this runtime take it only
   when a group owns the memory).  The function that said it may have
   returned since, and another function may stand at the same depth of
   the stack: the place alone does not tell them apart.  So it counts
   only when the frame it was said from is the very frame FN is called
   from now (the same frame pointer; the kernel keeps frame pointers),
   and the record of the function in that frame is as it was (it is
   wiped when its function returns).  */
static const struct tzd_who *kc2d_take(const void *fn, const void *frame,
				       unsigned long fp_same,
				       unsigned long fp_caller)
{
	unsigned long c = (unsigned long)frame;
	struct kc2d_gslot *s = gs_slot(c);
	const struct tzd_who *me = NULL;
	unsigned long i, k;

	if (!s || !s->n || s->n > NG || s->busy)
		return NULL;
	s->busy = 1;
	for (i = s->n; i-- > 0; ) {
		const struct kc2d_grant *g = &s->g[i];

		if (g->target != fn || !g->fp || !g->me)
			continue;
		/* Compiled into the caller: the same frame.  Called: right
		   below the caller's stack pointer, from that frame.  */
		if (!(c == g->cfa && g->fp == fp_same) &&
		    !(g->fp == fp_caller &&
		      c <= g->sp + 16 && g->sp + 16 - c <= GAP + 16))
			continue;
		if (g->me->fn != g->fn)
			continue;
		me = g->me;
		/* Taken: it was for one call.  */
		for (k = i + 1; k < s->n; k++)
			s->g[k - 1] = s->g[k];
		s->n--;
		break;
	}
	s->busy = 0;
	return me;
}

/* cc1tzd's code, at the start of a function that a group names.  */
noinline const struct tzd_who *tzd_grant_take(const void *fn, const void *frame)
{
	/* This function's caller is the code that takes: its frame pointer
	   lies between this frame and the start of its own frame (FRAME).
	   Anything else is not a frame pointer (code built without one):
	   nothing is read through it and nothing is taken.  */
	const unsigned long *own = __builtin_frame_address(0);
	const unsigned long *f = (const unsigned long *)*own;

	if (f <= own || (unsigned long)f > (unsigned long)frame - 16 ||
	    ((unsigned long)f & 7))
		return NULL;
	return kc2d_take(fn, frame, (unsigned long)f, *f);
}

/* A function of this runtime (memcpy, memmove, memset, the wipe) uses
   kc2d_take itself: FP_CALLER is its caller's frame pointer, which it
   reads in its own frame (kc2d_caller_fp).  */

/* ---- the reach of members, kept at run time (task #143) ---- */

/* A member annotated `// @tzd member=ST.F group=G writer=N1 reach=LIMIT`
   keeps its own bounds in every pointer, as in user space (libc2d
   reach.c).  When a function that holds G forms the member's address,
   cc1tzd calls tzd_reach_open: the ledger then says that the member at
   that address may be passed, up to WIDE bytes from its start, by the
   holders of G.  An access past the member fails its bounds check as
   always and the failure comes here (tzd_bounds_fail; the checked
   memcpy, memmove and memset of this runtime: kc2d_check_by).  It is
   let through only when the pointer is the member's (same base, same
   size), the access is inside the declared reach, and the function
   doing it holds the group -- wherever the pointer went in between.

   An explicit cast to another pointer type in a holder gives back the
   bounds of the pointer the member's address was formed from
   (tzd_reach_back): the way from a member back to its object.

   An entry ends with its memory: the wipe at the end of a scope and at
   the release of a slab object removes it (tzd_sh_wipe).  Memory that is
   released without a wipe keeps its entries until the member is opened
   again at that address (pages from the page allocator; the stack of a
   task that ended inside a function).

   The table has a fixed size: at most KC2D_REACH_LIMIT entries at one
   time (163840 as in user space; set when the kernel is built), and the
   kernel stops past it.  Nothing is opened before the lists of the
   groups are joined (kc2d_groups_init): no function holds a group until
   then, and a member that needs its reach earlier stops the start.  */
#define RC_N	(1UL << KC2D_REACH_BITS)
struct kc2d_reach {
	const char *addr;	/* NULL: free */
	unsigned long msize;	/* the member's own size */
	unsigned long wide;	/* its reach from addr */
	const char *ob;		/* bounds of the pointer it was formed from */
	unsigned long os;
	const char *gid;	/* the group: the address of its name */
};
static struct kc2d_reach rc_tab[RC_N];
/* 0, or the CPU that changes or reads the table + 1.  Interrupts are
   off meanwhile.  */
static unsigned long rc_owner;

static __always_inline unsigned long rc_lock(void)
{
	unsigned long fl = arch_local_irq_save();
	unsigned long me = (unsigned long)raw_smp_processor_id() + 1;

	BUILD_BUG_ON(KC2D_REACH_LIMIT * 2 > RC_N);
	/* A non-maskable interrupt that came while this CPU had the table:
	   it cannot wait for itself.  */
	if (READ_ONCE(rc_owner) == me)
		tzd_trap("kc2d: the ledger of the members' reach is needed "
			 "while this CPU is changing it (a non-maskable "
			 "interrupt)\n");
	while (cmpxchg(&rc_owner, 0UL, me) != 0UL)
		cpu_relax();
	return fl;
}

static __always_inline void rc_unlock(unsigned long fl)
{
	WRITE_ONCE(rc_owner, 0UL);
	arch_local_irq_restore(fl);
}

/* The members of one 64-byte piece of memory start at one slot: the
   release of a range looks at its pieces only.  */
static __always_inline unsigned long rc_slot(const char *a)
{
	return (((unsigned long)a >> 6) * 0x9E3779B97F4A7C15ul)
	       >> (64 - KC2D_REACH_BITS);
}

static struct kc2d_reach *rc_find(const char *addr, unsigned long msize)
{
	unsigned long i = rc_slot(addr), k;

	for (k = 0; k < RC_N && rc_tab[i].addr; i = (i + 1) & (RC_N - 1), k++)
		if (rc_tab[i].addr == addr && rc_tab[i].msize == msize)
			return &rc_tab[i];
	return NULL;
}

static __always_inline void rc_copy(struct kc2d_reach *d,
				    const struct kc2d_reach *s)
{
	d->addr = s->addr;
	d->msize = s->msize;
	d->wide = s->wide;
	d->ob = s->ob;
	d->os = s->os;
	d->gid = s->gid;
}

/* Take the entry at slot I out; the entries after it that it stood in
   the way of move up, so every entry stays reachable from its slot.  */
static void rc_del(unsigned long i)
{
	unsigned long j = i, k;

	for (;;) {
		j = (j + 1) & (RC_N - 1);
		if (!rc_tab[j].addr)
			break;
		k = rc_slot(rc_tab[j].addr);
		if (i <= j ? (i < k && k <= j) : (i < k || k <= j))
			continue;
		rc_copy(&rc_tab[i], &rc_tab[j]);
		i = j;
	}
	rc_tab[i].addr = NULL;
	WRITE_ONCE(rc_n, rc_n - 1);
}

/* The memory [p, p+n) ends: no entry of a member in it stays.  */
static noinline void rc_purge(const char *p, unsigned long n)
{
	const char *lo = p, *hi = p + n;
	unsigned long g, i, k, fl;

	fl = rc_lock();
	if ((n >> 6) >= RC_N / 8) {
		/* A large range: the whole table.  An entry that moves up
		   into slot I is looked at there.  */
		for (i = 0; i < RC_N && rc_n; ) {
			const char *a = rc_tab[i].addr;

			if (a && a >= lo && a < hi)
				rc_del(i);
			else
				i++;
		}
	} else {
		for (g = (unsigned long)lo >> 6;
		     g <= ((unsigned long)hi - 1) >> 6 && rc_n; g++) {
			i = rc_slot((const char *)(g << 6));
			for (k = 0; k < RC_N && rc_tab[i].addr; k++) {
				const char *a = rc_tab[i].addr;

				if (a >= lo && a < hi)
					rc_del(i);
				else
					i = (i + 1) & (RC_N - 1);
			}
		}
	}
	rc_unlock(fl);
}

void tzd_reach_open(const void *addr, unsigned long msize, unsigned long wide,
		    const void *ob, unsigned long os, const char *gid,
		    const struct tzd_who *who)
{
	const char *ca = addr, *cob = ob;
	struct kc2d_reach *e;
	unsigned long i, fl;

	if (!addr || kc2d_identity())
		return;
	/* Not known, or not around the member: the member's reach.  */
	if (!cob || ca < cob || (unsigned long)(ca - cob) > os ||
	    os - (unsigned long)(ca - cob) < msize)
		cob = ca, os = wide < msize ? msize : wide;
	if (wide <= msize && cob == ca && os <= msize)
		return;			/* nothing past the member */
	/* Only a holder of the group opens the member (a onetime function
	   forms the address like anyone when no holder called it).  */
	if (!tzd_holds(gid, who))
		return;
	fl = rc_lock();
	e = rc_find(ca, msize);
	if (!e) {
		if (rc_n >= KC2D_REACH_LIMIT) {
			rc_unlock(fl);
			tzd_trap("tzd: too many members with an open reach at "
				 "one time (the limit is set when the kernel "
				 "is built: TZD_REACH_LIMIT=N) (kc2d)\n");
		}
		for (i = rc_slot(ca); rc_tab[i].addr; i = (i + 1) & (RC_N - 1))
			;
		e = &rc_tab[i];
		e->addr = ca;
		e->msize = msize;
		WRITE_ONCE(rc_n, rc_n + 1);
	}
	e->wide = wide;
	e->ob = cob;
	e->os = os;
	e->gid = gid;
	rc_unlock(fl);
}

/* The entries at this moment (tzd_selftest.c looks at it).  */
unsigned long tzd_reach_count(void)
{
	return kc2d_identity() ? 0 : READ_ONCE(rc_n);
}

/* The entry of the pointer with bounds [B, B+S) into *E; 0: none.  */
static int rc_get(const char *b, unsigned long s, struct kc2d_reach *e)
{
	struct kc2d_reach *p;
	unsigned long fl;

	if (!b || kc2d_identity() || !READ_ONCE(rc_n))
		return 0;
	fl = rc_lock();
	p = rc_find(b, s);
	if (p)
		rc_copy(e, p);
	rc_unlock(fl);
	return p != NULL;
}

/* A bounds check of N bytes at A against [B, B+S) failed in WHO (null:
   a function that no group names, or a part of this runtime).  Returns
   only when the access is inside a member's open reach and WHO holds
   its group.  */
static noinline void rc_fail(const char *msg, const char *a, const char *b,
			     unsigned long s, unsigned long n,
			     const struct tzd_who *who)
{
	struct kc2d_reach e;
	unsigned long off;

	if (!rc_get(b, s, &e))
		kc2d_bounds_stop(msg, a, b, s, n);
	off = (unsigned long)(a - b);
	if (a < b || off > e.wide || n > e.wide - off) {
		/* Outside the reach too.  When the function does not hold
		   the group, say so: its cast back to the object around the
		   member gave it the member's bounds only.  */
		if (!tzd_holds(e.gid, who)) {
			kc2d_serial_puts("\n[kc2d] access outside a member "
					 "with a declared reach (a cast back "
					 "to the object around it is for "
					 "group ");
			kc2d_serial_puts(e.gid);
			kc2d_serial_puts(")");
			gp_explain(e.gid, who);
		} else {
			kc2d_serial_puts("\n[kc2d] access outside the declared "
					 "reach of a member of group ");
			kc2d_serial_puts(e.gid);
			kc2d_serial_puts(" (the reach: ");
			kc2d_serial_dec(e.wide);
			kc2d_serial_puts(" bytes from the member's start)");
		}
		kc2d_bounds_stop(msg, a, b, s, n);
	}
	if (tzd_holds(e.gid, who))
		return;
	kc2d_serial_puts("\n[kc2d] access past a member with a declared "
			 "reach of group ");
	kc2d_serial_puts(e.gid);
	gp_explain(e.gid, who);
	kc2d_bounds_stop(msg, a, b, s, n);
}

static void rc_hint(const char *b, unsigned long s)
{
	struct kc2d_reach e;

	if (!rc_get(b, s, &e))
		return;
	kc2d_serial_puts("\n[kc2d] the object is a member with a declared "
			 "reach of group ");
	kc2d_serial_puts(e.gid);
	kc2d_serial_puts(": the function is not named by the group (");
	kc2d_serial_puts(e.gid);
	kc2d_serial_puts(":");
	gp_put_list(e.gid, K_WRITER);
	gp_put_list(e.gid, K_ONETIME);
	kc2d_serial_puts(")");
}

void tzd_bounds_fail(const char *msg, const void *a, const void *b,
		     unsigned long s, unsigned long n,
		     const struct tzd_who *who)
{
	rc_fail(msg, a, b, s, n, who);
}

/* An explicit cast, in WHO, of a pointer at A with bounds [B, B+S) to
   another pointer type.  When the pointer is a member's with an open
   reach and WHO holds its group, the result has the bounds of the
   pointer the member's address was formed from; else its own.  */
struct tzd_abs {
	void *a;
	void *b;
	unsigned long s;
};
struct tzd_abs tzd_reach_back(const void *a, const void *b, unsigned long s,
			      const struct tzd_who *who)
{
	struct tzd_abs r;
	struct kc2d_reach e;

	r.a = (void *)a;
	r.b = (void *)b;
	r.s = s;
	if (!rc_get(b, s, &e) || !tzd_holds(e.gid, who))
		return r;
	r.b = (void *)e.ob;
	r.s = e.os;
	return r;
}

/* ---- whose memory is at an address ---- */

/* The slab that holds V, when slab caches have groups; or NULL.  */
static const struct folio *kc2d_slab_folio(unsigned long v)
{
	unsigned long pfn;
	const struct folio *folio;

	if (!gs_cnt || v < PAGE_OFFSET)
		return NULL;
	pfn = (v - PAGE_OFFSET) >> PAGE_SHIFT;
	if (pfn >= max_pfn || !pfn_valid(pfn))
		return NULL;
	folio = page_folio(pfn_to_page(pfn));
	return page_has_type(&folio->page) && folio_test_slab(folio) ? folio : NULL;
}

/* The group that owns the memory at V, or NULL.  */
static const char *kc2d_owner(unsigned long v)
{
	const struct kc2d_gv *e = gv_find(v, v + 1);

	if (e)
		return e->gid;
	if ((gid_pagecache || gid_pagetable || gs_cnt) && v >= PAGE_OFFSET) {
		unsigned long pfn = (v - PAGE_OFFSET) >> PAGE_SHIFT;
		struct page *page;
		struct folio *folio;
		unsigned long m;

		if (pfn >= max_pfn || !pfn_valid(pfn))
			return NULL;
		page = pfn_to_page(pfn);
		folio = page_folio(page);
		/* A slab, a page table, a free page of the buddy allocator:
		   their records use the same words for other things.  */
		if (page_has_type(&folio->page)) {
			unsigned long at;
			const struct kc2d_gslab *g;

			if (gid_pagetable && PageTable(page))
				return gid_pagetable;
			if (!gs_cnt || !folio_test_slab(folio))
				return NULL;
			g = gs_find(folio, v, v + 1, 0, &at);
			return g ? g->gid : NULL;
		}
		m = (unsigned long)READ_ONCE(folio->mapping);
		/* No mapping: not in the page cache (not yet, or no more).
		   The low bits: anonymous memory, a movable page.  */
		if (!m || (m & PAGE_MAPPING_FLAGS))
			return NULL;
		{
			/* A file of the anonymous inode has no pages of data
			   of its own; a driver hangs the pages of its buffer
			   on such a file's mapping to map them to a process
			   (the ring buffer of perf).  Not the page cache.  */
			const struct address_space *as = (const struct address_space *)m;
			const struct inode *host = READ_ONCE(as->host);
			const struct super_block *sb = host ? READ_ONCE(host->i_sb) : NULL;

			if (sb && sb->s_magic == ANON_INODE_FS_MAGIC)
				return NULL;
		}
		return gid_pagecache;
	}
	return NULL;
}

static void __noreturn kc2d_grp_fail(const char *gid, unsigned long v,
				     const struct tzd_who *who)
{
	kc2d_serial_puts("\n[kc2d] write to memory of group ");
	kc2d_serial_puts(gid);
	if (gv_find(v, v + 1))
		kc2d_serial_puts(" (a variable)");
	else if (kc2d_slab_folio(v))
		kc2d_serial_puts(" (an object of a slab cache)");
	else if (gid == gid_pagetable)
		kc2d_serial_puts(" (a page table)");
	else if (gid == gid_pagecache)
		kc2d_serial_puts(" (a page of the page cache)");
	kc2d_serial_puts(" at ");
	kc2d_serial_hex(v);
	gp_explain(gid, who);
	tzd_trap("tzd: write to memory of a group by a function that does "
		 "not hold the group (kc2d)\n");
}

/* A store at ADDR by WHO (cc1tzd: a store through a pointer, a memory
   output of an inline assembly, a pointer handed to assembly).  */
void tzd_grp_store(const void *addr, const struct tzd_who *who)
{
	const char *gid = kc2d_owner((unsigned long)addr);

	if (gid && !tzd_holds(gid, who))
		kc2d_grp_fail(gid, (unsigned long)addr, who);
}

/* The N bytes at D are written by the function of this runtime that
   ME names (memcpy, memmove, memset): every page of the range.  The
   permission of the call is taken only when a group owns some of it.  */
static __always_inline void kc2d_grp_span(const char *d, unsigned long n,
					  struct tzd_who *me, const void *frame,
					  unsigned long cfp, unsigned long taken)
{
	unsigned long v = (unsigned long)d, end = v + n;

	if (!READ_ONCE(tzd_reach_on) || !n || (long)v >= 0)
		return;
	/* The variables with a byte in the range.  */
	{
		const struct kc2d_gv *e = gv_find(v, end);

		for (; e && e < gv_tab + gv_cnt && e->lo < end; e++) {
			if (!taken) {
				me->by = kc2d_take(me->fn, frame, 0, cfp);
				taken = 1;
			}
			if (!tzd_holds(e->gid, me))
				kc2d_grp_fail(e->gid, v > e->lo ? v : e->lo, me);
		}
	}
	for (;;) {
		unsigned long pe = (v | (PAGE_SIZE - 1)) + 1;
		unsigned long he = !pe || pe > end ? end : pe;
		const struct folio *sf = kc2d_slab_folio(v);

		if (sf) {
			/* Every part of the objects in [v, he) that a
			   group owns.  */
			const struct kc2d_gslab *g;
			unsigned long from = 0, at = 0;

			while ((g = gs_find(sf, v, he, from, &at))) {
				if (!taken) {
					me->by = kc2d_take(me->fn, frame, 0, cfp);
					taken = 1;
				}
				if (!tzd_holds(g->gid, me))
					kc2d_grp_fail(g->gid, at, me);
				from = (unsigned long)(g - gs_tab) + 1;
			}
		} else {
			const char *gid = kc2d_owner(v);

			if (gid) {
				if (!taken) {
					me->by = kc2d_take(me->fn, frame, 0, cfp);
					taken = 1;
				}
				if (!tzd_holds(gid, me))
					kc2d_grp_fail(gid, v, me);
			}
		}
		v = pe;
		if (v >= end || !v)
			break;
	}
}

static __always_inline void kc2d_grp_range(const char *d, unsigned long n,
					   struct tzd_who *me, const void *frame,
					   unsigned long cfp)
{
	kc2d_grp_span(d, n, me, frame, cfp, 0);
}

/* A store of N bytes at ADDR by WHO (cc1tzd: an assignment wider than a
   word, a copy): every byte of it.  WHO is the storing function's own
   record: nothing to take.  */
void tzd_grp_store_range(const void *addr, unsigned long n,
			 const struct tzd_who *who)
{
	kc2d_grp_span(addr, n, (struct tzd_who *)who, NULL, 0, 1);
}

/* The names of this runtime's own functions that a group may list.  */
#define KC2D_NM(fn, pub) \
	__attribute__((weak, visibility("hidden"))) \
	const char __tzd_nm_##pub[] = #pub; \
	static const char kc2d_loc_##pub[] = "kc2d.c:" #pub; \
	static const struct kc2d_nm kc2d_nmrec_##pub \
	__attribute__((section("tzd_nm"), used, aligned(8))) = \
		{ __tzd_nm_##pub, (const void *)fn, 1, kc2d_loc_##pub }

/* The same for a name with '_' in it: SYM is the name the way cc1tzd
   spells it in the symbol ('_' doubled).  */
#define KC2D_NM2(fn, pub, sym) \
	__attribute__((weak, visibility("hidden"))) \
	const char __tzd_nm_##sym[] = #pub; \
	static const char kc2d_loc_##pub[] = "kc2d.c:" #pub; \
	static const struct kc2d_nm kc2d_nmrec_##pub \
	__attribute__((section("tzd_nm"), used, aligned(8))) = \
		{ __tzd_nm_##sym, (const void *)fn, 1, kc2d_loc_##pub }

/* The wipe of memory at its release (cc1tzd: __tzd_wipe (p, n)) is a
   write by this runtime's function, under the name tzd_wipe.  */
KC2D_NM2(tzd_sh_wipe, tzd_wipe, tzd__wipe);
static noinline void kc2d_grp_wipe(const char *p, unsigned long n,
				   const void *frame, unsigned long cfp)
{
	struct tzd_who me = { (const void *)tzd_sh_wipe, "tzd_wipe", NULL };

	kc2d_grp_range(p, n, &me, frame, cfp);
}

/* ----------------------------------------------------- checked mem/str */

static __always_inline void kc2d_check(tzd_ptr p, unsigned long n)
{
	if (!n)
		return;
	if (!p.base)
		kc2d_fail("tzd: null pointer access (kc2d)\n");
	if (p.addr < p.base || (unsigned long)(p.addr - p.base) > p.size ||
	    n > p.size - (unsigned long)(p.addr - p.base)) {
		kc2d_serial_puts("\n[kc2d] addr ");
		kc2d_serial_hex((unsigned long)p.addr);
		kc2d_serial_puts(" base ");
		kc2d_serial_hex((unsigned long)p.base);
		kc2d_serial_puts(" size ");
		kc2d_serial_hex(p.size);
		kc2d_serial_puts(" n ");
		kc2d_serial_hex(n);
		kc2d_fail("tzd: out-of-bounds pointer access (kc2d)\n");
	}
}

/* The same for a function of this runtime that a group may list (ME:
   memcpy, memmove, memset): past a member with an open reach the access
   goes through when the group lists it as onetime and a holder made the
   call.  The permission of the call is taken once (*TAKEN).  */
static __always_inline void kc2d_check_by(tzd_ptr p, unsigned long n,
					  struct tzd_who *me, const void *frame,
					  unsigned long cfp, unsigned long *taken)
{
	if (!n)
		return;
	if (!p.base)
		kc2d_fail("tzd: null pointer access (kc2d)\n");
	if (p.addr < p.base || (unsigned long)(p.addr - p.base) > p.size ||
	    n > p.size - (unsigned long)(p.addr - p.base)) {
		if (!*taken && !kc2d_identity() && READ_ONCE(rc_n)) {
			me->by = kc2d_take(me->fn, frame, 0, cfp);
			*taken = 1;
		}
		rc_fail("tzd: out-of-bounds pointer access (kc2d)\n",
			p.addr, p.base, p.size, n, me);
	}
}

/* Bytes from p.addr to the end of its bounds.  */
static __always_inline unsigned long kc2d_room(tzd_ptr p)
{
	if (!p.base)
		kc2d_fail("tzd: null pointer access (kc2d)\n");
	if (p.addr < p.base || (unsigned long)(p.addr - p.base) > p.size)
		kc2d_fail("tzd: out-of-bounds pointer access (kc2d)\n");
	return p.size - (unsigned long)(p.addr - p.base);
}

extern void *__memcpy(void *, const void *, size_t);
extern void *__memmove(void *, const void *, size_t);
extern void *__memset(void *, int, size_t);

tzd_ptr tzd_memcpy(tzd_ptr d, tzd_ptr s, unsigned long n);
tzd_ptr tzd_memmove(tzd_ptr d, tzd_ptr s, unsigned long n);
tzd_ptr tzd_memset(tzd_ptr d, int c, unsigned long n);
KC2D_NM(tzd_memcpy, memcpy);
KC2D_NM(tzd_memmove, memmove);
KC2D_NM(tzd_memset, memset);

tzd_ptr tzd_memcpy(tzd_ptr d, tzd_ptr s, unsigned long n)
{
	struct tzd_who me = { (const void *)tzd_memcpy, "memcpy", NULL };
	const void *frame = (char *)__builtin_frame_address(0) + 16;
	unsigned long cfp = kc2d_caller_fp();
	unsigned long taken = 0;

	kc2d_check_by(d, n, &me, frame, cfp, &taken);
	kc2d_check_by(s, n, &me, frame, cfp, &taken);
	kc2d_grp_span(d.addr, n, &me, frame, cfp, taken);
	if (n) {
		__memcpy(d.addr, s.addr, n);
		tzd_sh_copy(d.addr, s.addr, n);
	}
	return d;
}

tzd_ptr tzd_memmove(tzd_ptr d, tzd_ptr s, unsigned long n)
{
	struct tzd_who me = { (const void *)tzd_memmove, "memmove", NULL };
	const void *frame = (char *)__builtin_frame_address(0) + 16;
	unsigned long cfp = kc2d_caller_fp();
	unsigned long taken = 0;

	kc2d_check_by(d, n, &me, frame, cfp, &taken);
	kc2d_check_by(s, n, &me, frame, cfp, &taken);
	kc2d_grp_span(d.addr, n, &me, frame, cfp, taken);
	if (n) {
		tzd_sh_copy(d.addr, s.addr, n);
		__memmove(d.addr, s.addr, n);
	}
	return d;
}

tzd_ptr tzd_memset(tzd_ptr d, int c, unsigned long n)
{
	struct tzd_who me = { (const void *)tzd_memset, "memset", NULL };
	const void *frame = (char *)__builtin_frame_address(0) + 16;
	unsigned long cfp = kc2d_caller_fp();
	unsigned long taken = 0;

	kc2d_check_by(d, n, &me, frame, cfp, &taken);
	kc2d_grp_span(d.addr, n, &me, frame, cfp, taken);
	if (n) {
		__memset(d.addr, c, n);
		tzd_sh_clear(d.addr, n);
	}
	return d;
}

int tzd_memcmp(tzd_ptr a, tzd_ptr b, unsigned long n)
{
	const unsigned char *x = (const unsigned char *)a.addr;
	const unsigned char *y = (const unsigned char *)b.addr;
	unsigned long i;

	kc2d_check(a, n);
	kc2d_check(b, n);
	for (i = 0; i < n; i++)
		if (x[i] != y[i])
			return x[i] < y[i] ? -1 : 1;
	return 0;
}

tzd_ptr tzd_memchr(tzd_ptr s, int c, unsigned long n)
{
	unsigned long i;

	kc2d_check(s, n);
	for (i = 0; i < n; i++)
		if ((unsigned char)s.addr[i] == (unsigned char)c) {
			s.addr += i;
			return s;
		}
	return tzd_null();
}

unsigned long tzd_strlen(tzd_ptr s)
{
	unsigned long room = kc2d_room(s), i;

	for (i = 0; i < room; i++)
		if (!s.addr[i])
			return i;
	kc2d_fail("tzd: out-of-bounds pointer access (kc2d strlen)\n");
}

int tzd_strcmp(tzd_ptr a, tzd_ptr b)
{
	unsigned long ra = kc2d_room(a), rb = kc2d_room(b), i;

	for (i = 0; i < ra && i < rb; i++) {
		unsigned char x = a.addr[i], y = b.addr[i];

		if (x != y)
			return x < y ? -1 : 1;
		if (!x)
			return 0;
	}
	kc2d_fail("tzd: out-of-bounds pointer access (kc2d strcmp)\n");
}

int tzd_strncmp(tzd_ptr a, tzd_ptr b, unsigned long n)
{
	unsigned long ra = kc2d_room(a), rb = kc2d_room(b), i;

	for (i = 0; i < n; i++) {
		unsigned char x, y;

		if (i >= ra || i >= rb)
			kc2d_fail("tzd: out-of-bounds pointer access (kc2d strncmp)\n");
		x = a.addr[i];
		y = b.addr[i];
		if (x != y)
			return x < y ? -1 : 1;
		if (!x)
			return 0;
	}
	return 0;
}

#define KC2D_CTYPE(name, expr) \
	int tzd_##name(int c) { return (c >= 0 && c <= 255) ? (expr) : 0; }
KC2D_CTYPE(isdigit, c >= '0' && c <= '9')
KC2D_CTYPE(isxdigit, (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'f'))
KC2D_CTYPE(isspace, c == ' ' || (c >= '\t' && c <= '\r'))
KC2D_CTYPE(isupper, c >= 'A' && c <= 'Z')
KC2D_CTYPE(islower, c >= 'a' && c <= 'z')
KC2D_CTYPE(isalpha, (c | 32) >= 'a' && (c | 32) <= 'z')
KC2D_CTYPE(isalnum, ((c | 32) >= 'a' && (c | 32) <= 'z') || (c >= '0' && c <= '9'))
KC2D_CTYPE(isprint, c >= 0x20 && c < 0x7f)
int tzd_tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int tzd_toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

/* ----------------------------------- function-pointer interface (task #61)

   cc1tzd emits tzd_fn_reg where a function is erased to the generic
   void(*)(void) and tzd_fn_check at __tzd_fncast.  Kernel code is not
   annotated with __tzd_fncast, so tzd_fn_check is effectively never reached
   in the kernel; tzd_fn_reg only has to record without crashing.  A fixed
   open-addressing table (no allocator here); staying below 75% load keeps
   probing bounded, and overflow panics (fail-stop).  The table is .bss, so
   clear_bss zeroes it during early boot -- harmless, as nothing checks an
   entry before then.  */
#define FN_N (1u << 15)
static const void *fn_key[FN_N];
static unsigned long fn_id[FN_N];
static unsigned fn_cnt;

static unsigned fn_hash(const void *fn)
{
	unsigned long x = (unsigned long) fn;
	x ^= x >> 33; x *= 0xff51afd7ed558ccdUL;
	x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53UL;
	x ^= x >> 33;
	return (unsigned) x & (FN_N - 1);
}

void tzd_fn_reg(const void *fn, unsigned long id)
{
	unsigned i;
	if (!fn)
		return;
	i = fn_hash(fn);
	while (fn_key[i]) {
		if (fn_key[i] == fn) {
			if (fn_id[i] != id)
				tzd_trap("kc2d: a function is registered under two "
					 "interfaces (task #61)\n");
			return;
		}
		i = (i + 1) & (FN_N - 1);
	}
	if (fn_cnt * 4 >= FN_N * 3)
		tzd_trap("kc2d: function interface table full (task #61)\n");
	fn_key[i] = fn;
	fn_id[i] = id;
	fn_cnt++;
}

void tzd_fn_check(const void *fn, unsigned long id)
{
	unsigned i;
	if (!fn)
		return;
	for (i = fn_hash(fn); fn_key[i]; i = (i + 1) & (FN_N - 1))
		if (fn_key[i] == fn) {
			if (fn_id[i] == id)
				return;
			tzd_trap("kc2d: function pointer interface mismatch "
				 "(task #61)\n");
		}
	tzd_trap("kc2d: function pointer not registered for this interface "
		 "(task #61)\n");
}
