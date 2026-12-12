/* A thread-local object initialized with a non-null pointer is refused
   (task #83): each thread gets a copy of the TLS image, but the bounds
   registered at startup would cover one address only.  */
static char buf[8];
static __thread char *p = buf;
int main (void) { return p == 0; }
