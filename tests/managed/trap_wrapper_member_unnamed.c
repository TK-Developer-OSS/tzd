/* A member that is the whole struct is narrowed like any other member
   unless `#pragma tzd member_reach` names it (task #116).  */
typedef struct { unsigned long pgd; } pgd_t;
pgd_t top[512];

int main(void)
{
    unsigned long *p = &top->pgd;
    p[0] = 1;
    p[1] = 7;
    return 0;
}
