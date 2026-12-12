/* getifaddrs: libd reads the kernel's replies and hands the program a list
   of addresses; the program reads each one as the family says (an IPv6
   address is longer than struct sockaddr).  */
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <stdio.h>
int main(void)
{
    struct ifaddrs *l, *p;
    int n4 = 0, n6 = 0, other = 0;
    unsigned sum = 0;
    if (getifaddrs(&l) != 0) { perror("getifaddrs"); return 1; }
    for (p = l; p; p = p->ifa_next) {
        if (!p->ifa_addr) continue;
        if (p->ifa_addr->sa_family == AF_INET) {
            struct sockaddr_in *a = (struct sockaddr_in *) p->ifa_addr;
            sum += a->sin_addr.s_addr & 1; n4++;
        } else if (p->ifa_addr->sa_family == AF_INET6) {
            struct sockaddr_in6 *a = (struct sockaddr_in6 *) p->ifa_addr;
            sum += a->sin6_addr.s6_addr[15] & 1; sum += a->sin6_scope_id & 1; n6++;
        } else
            other++;
    }
    freeifaddrs(l);
    printf("getifaddrs ok: lo and the others were read (%s)\n", n4 + n6 + other > 0 ? "some" : "none");
    return n4 + n6 + other > 0 ? 0 : 1;
}
