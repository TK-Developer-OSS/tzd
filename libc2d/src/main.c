/* Process entry boundary for Managed C programs.

   cc1tzd emits the user's main() as __tzd_main.  Its argv/envp are
   managed pointers (values {addr, base, size}) to arrays of 8-byte pointer
   slots -- the same memory layout as C, so the arrays the C runtime (glibc's
   crt1 or libc2d's crt0) hands us are used in place.  Each slot gets its
   bounds registered (task #1 (b)): every string is bounded by its
   terminating NUL; the arrays by their terminating null slot.  Static
   initializers holding pointers are registered first.  Only linked when the
   program does not define a native main itself (libc2d's own tests do).  */
#include <d/pointer.h>
#include <d/shadow.h>

extern int __tzd_main(int argc, tzd_ptr argv, tzd_ptr envp);

static tzd_size_t str_size(const char *s)
{
    tzd_size_t n = 0;
    while (s[n])
        n++;
    return n + 1;
}

static tzd_ptr wrap_vector(char **v, tzd_size_t count)
{
    tzd_size_t i;
    for (i = 0; i < count; i++)
        tzd_sh_record(&v[i], tzd_ptr_make(v[i], str_size(v[i])));
    return tzd_ptr_make(v, (count + 1) * sizeof(char *));
}

/* The runtime's static set-up (bounds of static initializers, function
   interfaces) runs from .preinit_array, which the C library calls before
   .init_array: constructors (task #26) then see a set-up runtime, as on
   libd (libd_rt.c sets up before running .init_array).  main() calls it
   too, for a start-up that has no .preinit_array; it runs once.  */
static int runtime_ready;
static void runtime_init(void)
{
    extern void tzd_fn_init_static(void);
    extern void tzd_hp_start(void);
    if (runtime_ready)
        return;
    runtime_ready = 1;
    tzd_sh_init_static();
    tzd_fn_init_static();
    tzd_hp_start();
    tzd_grp_check();
}
__attribute__((section(".preinit_array"), used))
static void (*const runtime_preinit)(void) = runtime_init;

/* `#pragma tzd arg_block` (libc2d/src/argblock.c): linked only then.  */
extern void tzd_arg_block(char **argv, tzd_size_t argc, char **envp,
                          tzd_size_t envc) __attribute__((weak));

int main(int argc, char **argv, char **envp)
{
    tzd_size_t envc = 0;
    tzd_ptr av, ev = tzd_ptr_null();
    runtime_init();
    while (envp && envp[envc])
        envc++;
    av = wrap_vector(argv, (tzd_size_t) argc);
    if (envp)
        ev = wrap_vector(envp, envc);
    if (tzd_arg_block)
        tzd_arg_block(argv, (tzd_size_t) argc, envp, envc);
    tzd_reach_start();
    return __tzd_main(argc, av, ev);
}
