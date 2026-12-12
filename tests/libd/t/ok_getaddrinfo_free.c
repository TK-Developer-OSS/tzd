/* getaddrinfo hands out the address of a member of its own array
   element; freeaddrinfo goes back to the array from any element of the
   list (task #116: libd's own code, reworked so it does not step back
   across elements from the member).  Numeric host: no resolver.  */
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>

int main(void)
{
    struct addrinfo hints, *res, *p;
    int n = 0;
    memset(&hints, 0, sizeof hints);
    hints.ai_flags = AI_NUMERICHOST | AI_NUMERICSERV;
    if (getaddrinfo("127.0.0.1", "80", &hints, &res) != 0)
        return 1;
    for (p = res; p; p = p->ai_next) {
        struct sockaddr_in *sin = (struct sockaddr_in *) p->ai_addr;
        if (p->ai_family != AF_INET || sin->sin_port != htons(80))
            return 2;
        n++;
    }
    if (n < 2)
        return 3;
    /* Free in two parts, the second element's first.  */
    p = res->ai_next;
    res->ai_next = 0;
    freeaddrinfo(p);
    freeaddrinfo(res);
    return 0;
}
