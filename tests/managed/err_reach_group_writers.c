/* One group has one list of writers.  */
// @tzd member=ctx.total group=hashctx writer=main reach=through:hash
// @tzd member=ctx2.total group=hashctx writer=other reach=through:hash
struct ctx { long total[2]; long hash[4]; };
struct ctx2 { long total[2]; long hash[2]; };
int main(void) { return 0; }
