/* The functions the pointer gets to.  None of them is named by the
   group: each is found by the search.  */
#include <stdarg.h>
#include "rec.h"

void put_at(char *p, int i) { p[i] = 'B'; }

char first_saved(struct rec *r) { return r->saved[5]; }

char first_global(void) { return last_name[5]; }

void show_upper(char *p) { p[5] = 'A'; }

void call_show(struct ops *o, struct rec *r) { o->show(r->name); }

void take(char **out, struct rec *r) { *out = r->name; }

char logv(const char *fmt, ...)
{
    va_list ap;
    char *s;
    va_start(ap, fmt);
    s = va_arg(ap, char *);
    va_end(ap);
    return s[5] + fmt[0];
}

/* Give back what they are given: each caller gets its own pointer.  */
char *same(char *p) { return p; }

void via(char **out, char *p) { *out = p; }

/* Called by its other name: the search finds the function.  */
char peek_impl(char *p) { return p[6]; }
char peek(char *p) __attribute__((weak, alias("peek_impl")));

/* Reads inside the member (4 bytes), with the pointer as it came: it
   cannot reach past, and is not listed.  */
char inside(char *p) { return p[3]; }

/* Never given the pointer: not listed.  */
int unrelated(char *p) { return p[0]; }

/* A writer of the group casts the base's address back to the struct:
   from there on it is the struct's own pointer, and the function it is
   passed to stays inside its bounds (not listed).  */
int obj_helper(struct outer *o) { return o->extra[5]; }
int obj_use(struct base *p)
{
    struct outer *o = (struct outer *) p;
    return o->extra[3] + obj_helper(o);
}

/* Not a writer: its cast changes nothing, the access is past the member
   (listed).  */
int obj_peek(struct base *p) { return ((struct outer *) p)->extra[2]; }

/* The compiler's own spelling of memcpy is a call of the program too:
   the copy reads past the member, and the group does not name memcpy
   (listed).  */
void obj_copy(struct base *p, char *d) { __builtin_memcpy(d, p, sizeof(struct outer)); }
