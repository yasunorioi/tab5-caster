// caster_net.c — lwIP implementation of the socket half of the Zig caster's C
// shim (see caster_shim.h). The Zig lib (src/io_lwip.zig) externs these; this is
// the IDF-GCC-compiled backing. IPv4 only: addresses cross as a network-order
// u32 (struct in_addr.s_addr layout), ports in host order.

#include "caster_shim.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/inet.h"

long caster_sock_read(int fd, uint8_t *buf, size_t len) {
    return (long)recv(fd, buf, len, 0);
}

long caster_sock_write(int fd, const uint8_t *buf, size_t len) {
    return (long)send(fd, buf, len, 0);
}

void caster_sock_close(int fd) {
    close(fd);
}

void caster_sock_shutdown(int fd) {
    shutdown(fd, SHUT_RDWR);   // wake a blocked accept()/recv()
}

int caster_sock_connect(const char *host, uint16_t port) {
    struct addrinfo hints;
    memset(&hints, 0, sizeof hints);
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    char portstr[6];
    snprintf(portstr, sizeof portstr, "%u", (unsigned)port);

    struct addrinfo *res = NULL;
    if (getaddrinfo(host, portstr, &hints, &res) != 0 || res == NULL) return -1;

    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) { freeaddrinfo(res); return -1; }

    if (connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
        close(fd);
        freeaddrinfo(res);
        return -1;
    }
    freeaddrinfo(res);
    return fd;
}

int caster_sock_listen(uint32_t ip_be, uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) return -1;

    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = ip_be;              // already network order

    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) != 0) { close(fd); return -1; }
    if (listen(fd, 8) != 0)                                   { close(fd); return -1; }
    return fd;
}

int caster_sock_accept(int listen_fd, uint32_t *out_ip_be, uint16_t *out_port) {
    struct sockaddr_in peer;
    socklen_t plen = sizeof peer;
    int fd = accept(listen_fd, (struct sockaddr *)&peer, &plen);
    if (fd < 0) return -1;

    if (out_ip_be) *out_ip_be = peer.sin_addr.s_addr;   // network order
    if (out_port)  *out_port  = ntohs(peer.sin_port);   // host order
    return fd;
}

void caster_sock_set_rcvtimeo_ms(int fd, uint32_t ms) {
    struct timeval tv = { .tv_sec = ms / 1000, .tv_usec = (ms % 1000) * 1000 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
}

void caster_sock_set_sndtimeo_ms(int fd, uint32_t ms) {
    struct timeval tv = { .tv_sec = ms / 1000, .tv_usec = (ms % 1000) * 1000 };
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
}

void caster_sock_keepalive(int fd, int idle_secs, int intvl_secs, int count) {
    int on = 1;
    setsockopt(fd, SOL_SOCKET,  SO_KEEPALIVE, &on,         sizeof on);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle_secs,  sizeof idle_secs);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &intvl_secs, sizeof intvl_secs);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT,  &count,      sizeof count);
}
