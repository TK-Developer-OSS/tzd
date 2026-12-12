/* A record whose name is declared smaller than it is allocated.  */
// @tzd member=rec.name group=names writer=rec_fill onetime=memcpy reach=alloc
struct rec { int n; char *saved; char name[4]; };
struct ops { void (*show)(char *); };
extern char *last_name;
void rec_fill(struct rec *r);
void put_at(char *p, int i);
void keep(struct rec *r);
char first_saved(struct rec *r);
char first_global(void);
void show_upper(char *p);
void call_show(struct ops *o, struct rec *r);
void take(char **out, struct rec *r);
char logv(const char *fmt, ...);
char *same(char *p);
void via(char **out, char *p);
char peek(char *p);
char inside(char *p);
/* A struct with its base as first member: the base's address stands for
   the whole (reach=end), and a writer casts it back.  */
// @tzd member=outer.b group=obj writer=obj_use reach=end
struct base { int kind; };
struct outer { struct base b; int extra[8]; };
int obj_use(struct base *p);
int obj_peek(struct base *p);
int obj_helper(struct outer *o);
void obj_copy(struct base *p, char *d);
