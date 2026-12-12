/* The pragma form is gone: a member's annotation is a `// @tzd` comment.  */
#pragma tzd member_reach ctx.total through hash group g writer main
struct ctx { long total[2]; long hash[4]; };
int main(void) { return 0; }
