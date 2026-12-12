/* libc2d: the locks of the runtime's tables (hold.c, task #130).  */
#ifndef TZD_HOLD_H
#define TZD_HOLD_H

enum {
    TZD_LK_REACH,       /* reach.c: the ledger of open members */
    TZD_LK_ESC,         /* shadow.c: the kept pointers to locals */
    TZD_LK_SHINIT,      /* shadow.c: the bounds maps, once */
    TZD_LK_NAMES,       /* names.c: the joined tables, once */
    TZD_LK_FN,          /* fnabi.c: the functions and their interfaces */
    TZD_LK_HEAP,        /* stdlib.c: the allocator */
    TZD_LK_N
};

void tzd_lk_take(int k);
void tzd_lk_drop(int k);

#endif
