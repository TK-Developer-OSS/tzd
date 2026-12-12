/* Who stores into the memory of a group?  (tests/run_flow.sh)  */
int knob;
void set_knob(int v) { knob = v; }
/* Not named: gets the variable's address and stores through it.  */
static __attribute__((noinline)) void poke(int *p) { *p = 1; }
void bad_knob(void) { poke(&knob); }
/* Named.  */
void set_uid(struct thing *t) { t->uid.val = 1; }
/* Not named: a member of the group's part, a member inside one, the
   whole object, memset.  */
void bad_gid(struct thing *t) { t->gid = 2; }
void bad_inner(struct thing *t) { t->uid.val = 4; }
void bad_all(struct thing *t, struct thing *s) { *t = *s; }
extern void *memset(void *, int, unsigned long);
void bad_set(struct thing *t) { memset(&t->gid, 0, 4); }
/* Not named: memcpy and memset with a pointer to the whole object.  */
extern void *memcpy(void *, const void *, unsigned long);
void bad_copy(struct thing *t, struct thing *s) { memcpy(t, s, sizeof(*t)); }
void bad_clear(struct thing *t) { memset(t, 0, sizeof(*t)); }
/* A member outside the group's part: no one's business.  */
void ok_b(struct thing *t) { t->b = 3; }
/* Memory with no variable and no type: the search can take what a
   function returns as the memory of a group (--from).  */
extern char pool[];
static inline char *page_of(int n) { return pool + n * 4096; }
static inline char *page_at(int n) { return page_of(n); }
void fill_page(int n) { page_of(n)[0] = 1; }
void bad_page(int n) { char *p = page_at(n); p[1] = 2; }
/* An allocator: what was released comes back from the free list.  With
   attribute malloc the result is new memory; without, the search takes
   it for the released memory.  */
static void *freelist;
void rel(void *p) { freelist = p; }
__attribute__((malloc)) void *get_new(void) { return freelist; }
void *get_old(void) { return freelist; }
void drop_knob(void) { rel(&knob); }
void use_new(void) { int *p = get_new(); *p = 1; }
void use_old(void) { int *p = get_old(); *p = 1; }
/* A pointer with no type as a member: the search stops there; the
   group states the member (gk.h: kept=tab.data).  Through a typed
   member the search goes on.  */
struct tab t1 = { &knob };
void via_tab(struct tab *t) { *(int *)t->data = 1; }
struct tab2 t2 = { &knob };
void via_typed(struct tab2 *t) { *t->p = 1; }
/* The same when a function puts the pointer in the member; the group
   does not state this one: the search cannot follow.  */
void keep_tab3(struct tab3 *t) { t->arg = &knob; }
void via_tab3(struct tab3 *t) { *(int *)t->arg = 1; }

/* Group limits: members of an element of an array member, and members
   through a pointer to an element or to a struct member.  */
void set_lim(struct box *p, int i, long v) { p->lim[i].cur = v; }
__attribute__((noinline)) void sub_cur(struct lim *q, long v) { q->cur = v; }
__attribute__((noinline)) void sub_free(struct lim *q, long v) { q->cur = v; }
void via_one(struct boxref *h) { sub_cur(&h->t->one, 1); }
void via_arr(struct boxref *h) { sub_cur(&h->t->lim[2], 1); }
void bad_var(struct boxref *h, int i) { h->t->lim[i].max = 7; }
void bad_const(struct boxref *h) { h->t->lim[2].cur = 7; }
void bad_ptr(struct boxref *h, long v) { struct lim *q = h->t->lim + 3; q->cur = v; }
void other_lim(struct lim *mine) { sub_free(mine, 2); }
void plain_b(struct box *p) { p->b = 1; }

/* Groups space_top and node_owner: a member of an unnamed struct, and
   members of a member that is a struct.  */
void set_pgd(struct space *s, void *p) { s->pgd = p; }
void bad_pgd(struct space *s, void *p) { s->pgd = p; }
void bad_base(struct space *s) { s->base = 1; }
void ok_a(struct space *s) { s->a = 1; s->c = 2; s->d = 3; }
void set_mode(struct node *n) { n->mode = 1; }
void bad_nuid(struct wrap *w) { w->node.uid = 0; }
void bad_ngid(struct node *n) { n->gid = 0; }
void ok_x(struct node *n, struct wrap *w) { n->x = 1; w->node.y = 2; w->tail = 3; }
void bad_node(struct wrap *w, struct node *n) { w->node = *n; }

/* A function with a name (a writer of group limits) copies and clears
   a whole struct thing: a store into the memory of group ident, which
   does not name it.  (In a function with a name the grant for memcpy
   stands between the argument and the call.)  */
void named_copy(struct thing *d, struct thing *s) { memcpy(d, s, sizeof(*d)); }
void named_clear(struct thing *d) { memset(d, 0, sizeof(*d)); }

/* The bytes of start and end are also those of rcu (a union).  */
void set_range(struct area *a) { a->start = 1; a->end = 2; }
void put_link(struct link *l) { l->next = 0; }
void free_area(struct area *a) { put_link(&a->rcu); }
void bad_rcu(struct area *a) { a->rcu.func = 0; }
void ok_flags(struct area *a) { a->flags = 1; }
