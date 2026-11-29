#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct sockaddr_in addr;
    struct sockaddr_in peer;
    socklen_t          plen;
    char               ip[INET_ADDRSTRLEN];
    char               buf[1024];
    int                port = argc > 1 ? atoi(argv[1]) : 7001;
    int                one  = 1;
    int                lfd;
    int                cfd;
    ssize_t            n;

    setvbuf(stdout, NULL, _IOLBF, 0);

    lfd = socket(AF_INET, SOCK_STREAM, 0);
    printf("echoserver: socket fd=%d\n", lfd);

    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        printf("echoserver: bind: %s\n", strerror(errno));
        return 1;
    }

    if (listen(lfd, 4) < 0) {
        printf("echoserver: listen: %s\n", strerror(errno));
        return 1;
    }
    printf("echoserver: listening on 0.0.0.0:%d\n", port);

    for (;;) {
        plen = sizeof(peer);
        cfd  = accept(lfd, (struct sockaddr *)&peer, &plen);
        if (cfd < 0) {
            printf("echoserver: accept: %s\n", strerror(errno));
            return 1;
        }
        inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip));
        printf("echoserver: accepted fd=%d from %s:%d\n", cfd, ip, ntohs(peer.sin_port));

        while ((n = read(cfd, buf, sizeof(buf))) > 0) write(cfd, buf, (size_t)n);

        printf("echoserver: client closed\n");
        close(cfd);
    }
}
