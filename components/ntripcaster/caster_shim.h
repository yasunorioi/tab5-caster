// caster_shim.h — the C-ABI contract the Zig ntripcaster lib externs.
//
// ~/ntripcaster's lwip backend (src/os_lwip.zig, src/io_lwip.zig) does NOT
// @cImport FreeRTOS / lwIP (Zig 0.16 translate-c can't resolve newlib's
// #include_next layering). Instead it declares these primitives as `extern fn`
// and the firmware implements them with the IDF GCC toolchain:
//   - OS / sync / time  -> caster_os.c
//   - sockets (lwIP)    -> caster_net.c
//   - console log sink  -> caster_glue.c (see caster.h)
//
// Signatures must match the Zig `extern fn` declarations exactly. Opaque handles
// cross as void* (?*anyopaque); IPv4 addresses cross as a network-order u32 and
// ports in host order.

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ── time / sleep ─────────────────────────────────────────────────────────────
int64_t caster_time_us(void);          // monotonic microseconds since boot
void     caster_sleep_ns(uint64_t ns);

// ── mutex (FreeRTOS recursive-free mutex) ────────────────────────────────────
void *caster_mutex_create(void);
void  caster_mutex_lock(void *h);
void  caster_mutex_unlock(void *h);

// ── manual-reset event (set stays set until cleared) ─────────────────────────
void *caster_event_create(void);
void  caster_event_set(void *h);
void  caster_event_clear(void *h);
void  caster_event_wait(void *h);

// ── binary semaphore (created empty; take blocks until give) ─────────────────
void *caster_sem_binary_create(void);
void  caster_sem_give(void *h);
void  caster_sem_take_block(void *h);
void  caster_sem_delete(void *h);

// ── tasks ────────────────────────────────────────────────────────────────────
// Returns 0 on success, non-zero on failure (os_lwip.zig: `if (ok != 0) fail`).
// stack_bytes is in BYTES (ESP-IDF's xTaskCreate takes bytes, not words).
int  caster_task_create(void (*entry)(void *), void *arg,
                        unsigned int stack_bytes, unsigned int prio);
void caster_task_delete_self(void);

// ── sockets (IPv4, lwIP) ─────────────────────────────────────────────────────
long caster_sock_read(int fd, uint8_t *buf, size_t len);
long caster_sock_write(int fd, const uint8_t *buf, size_t len);
void caster_sock_close(int fd);
void caster_sock_shutdown(int fd);                       // SHUT_RDWR
int  caster_sock_connect(const char *host, uint16_t port);
int  caster_sock_listen(uint32_t ip_be, uint16_t port);  // ip_be: network order
int  caster_sock_accept(int listen_fd, uint32_t *out_ip_be, uint16_t *out_port);
void caster_sock_set_rcvtimeo_ms(int fd, uint32_t ms);
void caster_sock_set_sndtimeo_ms(int fd, uint32_t ms);
void caster_sock_keepalive(int fd, int idle_secs, int intvl_secs, int count);

#ifdef __cplusplus
}
#endif
