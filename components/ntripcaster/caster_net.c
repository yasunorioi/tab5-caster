// caster_net.c — lwIP socket side of the caster shim (see caster_shim.h).
//
// Compiled by the IDF GCC toolchain so it sees the real lwip/sockets.h. The Zig
// io_lwip.zig backend calls these instead of @cImporting the lwIP headers.
//
// IPv4 base kit only. Address representation across the ABI: `uint32_t ip_be`
// carries the four octets in network byte order (the exact bit pattern of
// struct in_addr.s_addr), ports cross in host order. See caster_shim.h.

#include "caster_shim.h"

#include <string.h>
#include <stdio.h>

#include "lwip/sockets.h"
#include "lwip/netdb.h"

long caster_sock_read(int fd, void *buf, size_t len)
{
    return (long)lwip_read(fd, buf, len);
}

long caster_sock_write(int fd, const void *buf, size_t len)
{
    return (long)lwip_write(fd, buf, len);
}

void caster_sock_close(int fd)
{
    lwip_close(fd);
}

void caster_sock_shutdown(int fd)
{
    lwip_shutdown(fd, SHUT_RDWR);
}

int caster_sock_connect(const char *host, uint16_t port)
{
    char port_str[8];
    snprintf(port_str, sizeof(port_str), "%u", (unsigned)port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET; // lwIP base kit: IPv4
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *res = NULL;
    if (lwip_getaddrinfo(host, port_str, &hints, &res) != 0 || res == NULL) {
        return -1;
    }

    int fd = lwip_socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) {
        lwip_freeaddrinfo(res);
        return -1;
    }
    if (lwip_connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
        lwip_close(fd);
        lwip_freeaddrinfo(res);
        return -1;
    }
    lwip_freeaddrinfo(res);
    return fd;
}

int caster_sock_listen(uint32_t ip_be, uint16_t port)
{
    int fd = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    int one = 1;
    lwip_setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    sa.sin_addr.s_addr = ip_be; // already network-order octets

    if (lwip_bind(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
        lwip_close(fd);
        return -1;
    }
    if (lwip_listen(fd, 8) != 0) {
        lwip_close(fd);
        return -1;
    }
    return fd;
}

int caster_sock_accept(int listen_fd, uint32_t *out_ip_be, uint16_t *out_port)
{
    struct sockaddr_in sa;
    socklen_t len = sizeof(sa);
    memset(&sa, 0, sizeof(sa));
    int fd = lwip_accept(listen_fd, (struct sockaddr *)&sa, &len);
    if (fd < 0) return -1;
    if (out_ip_be) *out_ip_be = sa.sin_addr.s_addr;
    if (out_port) *out_port = ntohs(sa.sin_port);
    return fd;
}

void caster_sock_set_rcvtimeo_ms(int fd, uint32_t ms)
{
    struct timeval tv = { .tv_sec = ms / 1000, .tv_usec = (ms % 1000) * 1000 };
    lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
}

void caster_sock_set_sndtimeo_ms(int fd, uint32_t ms)
{
    struct timeval tv = { .tv_sec = ms / 1000, .tv_usec = (ms % 1000) * 1000 };
    lwip_setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

void caster_sock_keepalive(int fd, int idle_secs, int intvl_secs, int count)
{
    int one = 1;
    lwip_setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof(one));
    lwip_setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle_secs, sizeof(idle_secs));
    lwip_setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &intvl_secs, sizeof(intvl_secs));
    lwip_setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count));
}
