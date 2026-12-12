/* A weak object defined in this unit is refused (task #83): the link may
   pick a strong definition of another size from another unit, while the
   pointers made here would carry this definition's size.  */
static int dflt[1];
extern int table[1] __attribute__((weak, alias("dflt")));
int main (void) { return table[0]; }
