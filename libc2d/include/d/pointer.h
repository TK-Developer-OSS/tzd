/* libc2d: managed pointer object (hand-lowered form).

   PROVISIONAL REPRESENTATION (task #1 undecided): {addr, base, size}.
   Everything goes through the functions below, so the representation can
   be swapped without touching callers.  The compiler will eventually emit
   these operations for ordinary pointer syntax.

   tzd_ptr_pointer() is the only way to get a native pointer out.  User code
   never calls it; only libc2d leaf code (syscall layer) does.  */
#ifndef D_POINTER_H
#define D_POINTER_H

typedef __SIZE_TYPE__ tzd_size_t;
typedef __PTRDIFF_TYPE__ tzd_ptrdiff_t;

typedef struct tzd_ptr {
    char *addr;      /* current address                         */
    char *base;      /* start of the allocation it derives from */
    tzd_size_t size;   /* size of that allocation in bytes        */
} tzd_ptr;

/* Violation handler (placeholder for exceptions, task #6): prints msg to
   fd 2 and terminates with status 134.  Never returns.  */
void tzd_trap(const char *msg) __attribute__((noreturn));
void tzd_trap_bounds(const char *msg, const void *addr, const void *base,
                     tzd_size_t size, tzd_size_t n) __attribute__((noreturn));
void tzd_trap_ptr(const char *msg, const void *addr, const void *base,
                  tzd_size_t size) __attribute__((noreturn));

tzd_ptr tzd_ptr_null(void);
tzd_ptr tzd_ptr_make(void *base, tzd_size_t size);          /* whole allocation */
tzd_ptr tzd_ptr_add(tzd_ptr p, tzd_ptrdiff_t n);              /* not checked here */
tzd_ptrdiff_t tzd_ptr_diff(tzd_ptr a, tzd_ptr b);             /* same base only   */
int   tzd_ptr_valid(tzd_ptr p, tzd_size_t n);               /* n bytes at p ok? */
void  tzd_ptr_check(tzd_ptr p, tzd_size_t n);               /* trap if not      */
unsigned char tzd_ptr_load8(tzd_ptr p);
void  tzd_ptr_store8(tzd_ptr p, unsigned char v);

/* Native pointer to n checked bytes at p.  libd-internal use only.  The
   bytes from p on count as written (code that is not checked gets them).  */
void *tzd_ptr_pointer(tzd_ptr p, tzd_size_t n);
/* The same for n bytes that leave the process (write(2)): they must have
   been written.  */
void *tzd_ptr_pointer_out(tzd_ptr p, tzd_size_t n);

/* The heap map (task #8; libc2d stdlib.c): which 16-byte granules of the
   heap belong to a live block and which were ever written.  */
extern unsigned long tzd_hp_lo, tzd_hp_span;
extern unsigned char *tzd_hp_map;
void  tzd_hp_wrote(const void *p, tzd_size_t n);
void  tzd_hp_read(const void *p, tzd_size_t n);
void *tzd_hp_handout(void *addr, const void *base, tzd_size_t size);
void  tzd_hp_copy(void *dst, const void *src, tzd_size_t n);
int   tzd_hp_live(const void *p);
void *tzd_hp_part(const void *addr, const void *base, tzd_size_t size);

extern unsigned long tzd_reach_on;
/* Who is acting (task #120, #121; libc2d names.c).  FN is the function's
   address when the function is named by a group (its own name or a group
   name given to it), else null; NAME is for messages; BY is the function
   that called it and lent it the permission it held, for that call.  */
struct tzd_who {
    const void *fn;
    const char *name;
    const struct tzd_who *by;
};
/* Right before a call, in a function that is named by a group: the call
   goes to TARGET, made by ME, whose frame is FRAME (__builtin_dwarf_cfa).
   At the start of such a function FN with frame FRAME: the caller's ME
   when the call was made to FN and FN stands where the callee of that
   call stands on the stack (names.c), else null.  */
void  tzd_grant_set(const void *target, const struct tzd_who *me,
                    const void *frame);
const struct tzd_who *tzd_grant_take(const void *fn, const void *frame);
void  tzd_grant_threads(void);
/* Does WHO hold group GID (the address of the group's name): a writer,
   or a onetime function called by a holder?  */
int   tzd_holds(const char *gid, const struct tzd_who *who);
/* For the hand-written functions of the runtime that a group may name
   (puts, printf, strdup): the record of the function, its name in the
   table, and its checks done as itself.  */
struct tzd_nm_rec {
    const char *name;
    const void *fn;
    tzd_size_t how;
    const char *where;
};
#define TZD_NM(fn, pub) \
    __attribute__((weak, visibility("hidden"))) \
    const char __tzd_nm_##pub[] = #pub; \
    __attribute__((section("tzd_nm"), used, aligned(8))) \
    static const struct tzd_nm_rec tzd_nmrec_##fn \
        = { __tzd_nm_##pub, (const void *) fn, 2, 0 }
#define TZD_WHO(me, fn, pub) \
    struct tzd_who me = { (const void *) fn, #pub, \
        tzd_reach_on ? tzd_grant_take((const void *) fn, \
                                      __builtin_dwarf_cfa()) : 0 }
/* What a hand-written function does with the pointers it is given, for
   the search that follows the pointers of a group through the program
   (bin/tzd-flow, task #124; the records are described in cc1tzd's
   tzd-pass.cc).  cc1tzd writes these for the functions it compiles; a
   function written by hand says it here, next to its code.
   "f ID NPARAMS VARIADIC NAMES WHERE" starts a function; "c P0 WHERE":
   it reads or writes through its first parameter (a bounds check as
   itself); "r P0": it returns it.  A function with the "f" line alone
   takes its pointers and neither keeps nor follows them.  */
#define TZD_FLOW(text) \
    __asm__(".pushsection .tzd_flow,\"\",@progbits\n" \
            ".ascii \"" text "\"\n.popsection")
void  tzd_ptr_check_who(tzd_ptr p, tzd_size_t n, const struct tzd_who *who);
tzd_size_t tzd_str_len_who(tzd_ptr s, const struct tzd_who *who);
void  tzd_holds_explain(const char *gid, const struct tzd_who *who);
void  tzd_names_check(void);

/* Write groups (task #79; libc2d group.c): WHO stores at ADDR, which
   lies in section tzd_grp.  Traps unless WHO holds the group of the
   object there.  */
void  tzd_grp_store(const void *addr, const struct tzd_who *who);
/* Member reach at run time (task #116, #119; libc2d reach.c).  */
extern unsigned long tzd_reach_n, tzd_reach_on;
void  tzd_reach_open(const void *addr, tzd_size_t msize, tzd_size_t wide,
                     const void *ob, tzd_size_t os,
                     const char *gid, const struct tzd_who *who);
struct tzd_abs { void *a; void *b; tzd_size_t s; };
struct tzd_abs tzd_reach_back(const void *a, const void *b, tzd_size_t s,
                              const struct tzd_who *who);
void  tzd_reach_start(void);
void  tzd_reach_purge(const void *p, tzd_size_t n);
void  tzd_bounds_fail(const char *msg, const void *a, const void *b,
                      tzd_size_t s, tzd_size_t n, const struct tzd_who *who);
void  tzd_grp_check(void);

#endif
