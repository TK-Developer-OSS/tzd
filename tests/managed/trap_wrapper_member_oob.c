/* The wrapper's member keeps the array's bounds, not more.  */
/* Named: user mode does not assume it (task #116).  */
// @tzd member=pgd_t.pgd group=g writer=main reach=alloc
typedef struct { unsigned long pgd; } pgd_t;
pgd_t top[512];

int main(void)
{
    unsigned long *p = &top->pgd;
    p[512] = 7;
    return 0;
}
