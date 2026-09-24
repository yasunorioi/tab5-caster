// caster_shim.h — primitive-only C ABI between the firmware and the Zig caster.
//
// Why this exists: Zig 0.16's `@cImport` (translate-c) cannot resolve the
// `#include_next <sys/reent.h>` layering that ESP-IDF's newlib platform_include
// shim relies on (translate-c does not continue an #include_next across
// -isystem dirs, though `zig cc` does). That makes @cImport of any
// FreeRTOS/lwIP/newlib header fail on this toolchain. So instead of translating
// those headers on the Zig side, we compile these thin wrappers with the IDF
// GCC toolchain (which sees the real headers natively) and expose a tiny ABI of
// primitive-typed functions. The Zig backends (os_lwip.zig / io_lwip.zig) just
// `extern fn` these — no struct layouts or constants cross the boundary.
//
// Ownership / representation conventions:
//   - FreeRTOS handles (mutex / event group / semaphore / task) are opaque
//     `void *`. The Zig side stores them as `?*anyopaque` and never inspects
//     them.
//   - Sockets are lwIP fds (`int`), passed as-is.
//   - IPv4 addresses cross as a `uint32_t` holding the 4 octets in network byte
//     order (octet[0] in the least-significant byte — i.e. the exact bit
//     pattern of `struct in_addr.s_addr`). Ports cross in host byte order.

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ── log sink (implemented in caster_glue.c) ──────────────────────────────────
void caster_console_write(const char *data, size_t len);

// ── time / sleep (caster_os.c) ───────────────────────────────────────────────
// Monotonic microseconds since boot (esp_timer). The caster only ever takes
// differences, so a boot-relative clock is sufficient.
int64_t caster_time_us(void);
// Sleep at least `ns` nanoseconds, rounded up to a whole FreeRTOS tick (min 1).
void caster_sleep_ns(uint64_t ns);

// ── mutex (caster_os.c) ──────────────────────────────────────────────────────
void *caster_mutex_create(void);
void caster_mutex_lock(void *h);
void caster_mutex_unlock(void *h);

// ── event group — single bit, blocking wait (caster_os.c) ────────────────────
void *caster_event_create(void);
void caster_event_set(void *h);
void caster_event_clear(void *h);
void caster_event_wait(void *h); // blocks until the bit is set

// ── binary semaphore — thread join handshake (caster_os.c) ───────────────────
void *caster_sem_binary_create(void);
void caster_sem_give(void *h);
void caster_sem_take_block(void *h); // blocks forever for one give
void caster_sem_delete(void *h);

// ── task (caster_os.c) ───────────────────────────────────────────────────────
// Spawn a FreeRTOS task running `entry(arg)`. `stack_bytes` is the ESP-IDF
// xTaskCreate stack depth in BYTES. Returns 0 on success, -1 on failure.
int caster_task_create(void (*entry)(void *), void *arg,
                       unsigned stack_bytes, unsigned prio);
// Delete the calling task (the Zig task trampoline calls this on return).
void caster_task_delete_self(void);

// ── sockets (caster_net.c) ───────────────────────────────────────────────────
// read/write return the byte count, or <0 on error (write returns <=0 on error).
long caster_sock_read(int fd, void *buf, size_t len);
long caster_sock_write(int fd, const void *buf, size_t len);
void caster_sock_close(int fd);
void caster_sock_shutdown(int fd); // SHUT_RDWR — wakes a blocked accept/read

// Outbound connect (DNS + socket + connect). `host` is NUL-terminated.
// Returns the connected fd, or -1 on failure.
int caster_sock_connect(const char *host, uint16_t port);

// bind + listen on ip_be:port (IPv4). Returns the listening fd, or -1.
int caster_sock_listen(uint32_t ip_be, uint16_t port);

// accept one connection. On success returns the fd and writes the peer's IPv4
// (network-order octets, as for ip_be) and port (host order). Returns -1 on
// failure.
int caster_sock_accept(int listen_fd, uint32_t *out_ip_be, uint16_t *out_port);

// socket options (failures are swallowed — best effort tuning).
void caster_sock_set_rcvtimeo_ms(int fd, uint32_t ms);
void caster_sock_set_sndtimeo_ms(int fd, uint32_t ms);
void caster_sock_keepalive(int fd, int idle_secs, int intvl_secs, int count);

#ifdef __cplusplus
}
#endif
