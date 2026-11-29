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
    struct sockaddr_in peer;
    const char        *msg = "hello socket\n";
    char               buf[64];
    int                port = argc > 1 ? atoi(argv[1]) : 7000;
    int                fd;
    ssize_t            n;

    setvbuf(stdout, NULL, _IOLBF, 0);

    memset(&peer, 0, sizeof(peer));
    peer.sin_family = AF_INET;
    peer.sin_port   = htons(port);
    inet_pton(AF_INET, "10.0.2.2", &peer.sin_addr);

    fd = socket(AF_INET, SOCK_STREAM, 0);
    printf("echo: socket fd=%d\n", fd);

    printf("echo: connect 10.0.2.2:%d\n", port);
    if (connect(fd, (struct sockaddr *)&peer, sizeof(peer)) < 0) {
        printf("echo: connect: %s\n", strerror(errno));
        close(fd);
        return 1;
    }
    printf("echo: connect ok\n");

    n = write(fd, msg, strlen(msg));
    printf("echo: sent %zd bytes\n", n);
    n = read(fd, buf, sizeof(buf));
    printf("echo: recv %zd bytes: %.*s", n, (int)n, buf);

    close(fd);
    return 0;
}
