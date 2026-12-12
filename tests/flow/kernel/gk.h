/* Kernel mode (task #144): the memory of two groups, given to every
   unit with -include as the kernel's lists are.  */
// @tzd variable=knob group=settings writer=set_knob
// @tzd memory=slab:thing fields=thing.uid..gid group=ident writer=set_uid onetime=memset
// @tzd memory=pages group=pages writer=fill_page
struct inner { int val; };
struct thing { long a; struct inner uid; int gid; long b; };
/* A pointer to the group's memory is kept in a member with no type:
   the group states the member (tab.data); tab3.arg is not stated.  */
struct tab { void *data; };
struct tab2 { int *p; };
struct tab3 { void *arg; };
// @tzd kept=tab.data group=settings
/* A member that is an array of structs, and one that is a struct: a
   store into a member of an element, and a store into a member through
   a pointer to the element or the struct, are stores into the group's
   memory.  */
// @tzd memory=slab:box fields=box.lim..one group=limits writer=set_lim,named_copy,named_clear
struct lim { long cur, max; };
struct box { long a; struct lim lim[4]; struct lim one; long b; };
struct boxref { struct box *t; };
/* fields= names a member of an unnamed struct as C does (space.pgd),
   and a member of a member that is a struct by its path
   (wrap.node.mode..gid: members mode to gid of member node).  */
// @tzd memory=slab:space fields=space.pgd..base group=space_top writer=set_pgd
// @tzd memory=slab:wrapcache fields=wrap.node.mode..gid group=node_owner writer=set_mode
struct space { long count; struct { long a; void *pgd; long base; long c; }; long d; };
struct node { long x; int mode; int uid; int gid; long y; };
struct wrap { long pad[3]; struct node node; long tail; };
/* Members that share their bytes with another member through a union
   (an RCU link laid over two members): a store into that member, also
   through a pointer to it, is a store into the group's memory.  */
// @tzd memory=slab:area fields=area.start..end group=area_range writer=set_range
struct link { struct link *next; void (*func)(struct link *); };
struct area { union { struct { unsigned long start, end; }; struct link rcu; }; long flags; };
