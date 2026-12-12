/* The address of rec.name is formed here and goes on: to another file
   as an argument, into a struct member, into a global, through a
   function pointer, through an out parameter, as a variable argument.  */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "rec.h"
char *last_name;

void rec_fill(struct rec *r)
{
    char *p = r->name;
    memcpy(p, "abcdefg", 8);
}

void keep(struct rec *r)
{
    r->saved = r->name;
    last_name = r->name;
}

/* Through same() and via(): this one has the member's address ...  */
static char member_user(struct rec *r)
{
    char *t = same(r->name), *u;
    via(&u, r->name);
    return t[5] + u[5];
}

/* ... and this one its own buffer: the member's address does not come
   back to it from the same two functions.  */
static char plain_user(void)
{
    char buf[8] = "plain";
    char *t = same(buf), *u;
    via(&u, buf);
    return t[1] + u[1];
}

static struct ops table = { show_upper };

int main(void)
{
    struct rec *r = malloc(sizeof *r + 12);
    char *q;
    rec_fill(r);
    put_at(r->name, 1);
    keep(r);
    first_saved(r);
    first_global();
    call_show(&table, r);
    take(&q, r);
    logv("x", r->name);
    member_user(r);
    plain_user();
    peek(r->name);
    inside(r->name);
    /* A function of the runtime written by hand: it says itself what it
       does with the pointer.  */
    puts(r->name);
    free(r);
    {
        struct outer *o = malloc(sizeof *o);
        o->b.kind = 1;
        obj_use(&o->b);
        obj_peek(&o->b);
        { char tmp[sizeof *o]; obj_copy(&o->b, tmp); }
    }
    return q[5] != 'f';
}
