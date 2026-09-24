// caster_os.c — FreeRTOS / esp_timer side of the caster shim (see caster_shim.h).
//
// Compiled by the IDF GCC toolchain, so it sees the real FreeRTOS + esp_timer
// headers. The Zig os_lwip.zig backend calls these instead of @cImporting
// freertos/*.h (which Zig 0.16 translate-c cannot digest).

#include "caster_shim.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"
#include "esp_timer.h"

// The single bit the ResetEvent uses (matches os_lwip.zig's old BIT = 0x1).
#define CASTER_EVENT_BIT ((EventBits_t)0x1)

// ── time / sleep ─────────────────────────────────────────────────────────────

int64_t caster_time_us(void)
{
    return esp_timer_get_time();
}

void caster_sleep_ns(uint64_t ns)
{
    const uint64_t ns_per_tick = 1000000000ULL / configTICK_RATE_HZ;
    uint64_t ticks = (ns + ns_per_tick - 1) / ns_per_tick;
    if (ticks == 0) ticks = 1; // a sub-tick sleep still yields for one tick
    vTaskDelay((TickType_t)ticks);
}

// ── mutex ────────────────────────────────────────────────────────────────────

void *caster_mutex_create(void)
{
    return (void *)xSemaphoreCreateMutex();
}

void caster_mutex_lock(void *h)
{
    xSemaphoreTake((SemaphoreHandle_t)h, portMAX_DELAY);
}

void caster_mutex_unlock(void *h)
{
    xSemaphoreGive((SemaphoreHandle_t)h);
}

// ── event group (single bit) ─────────────────────────────────────────────────

void *caster_event_create(void)
{
    return (void *)xEventGroupCreate();
}

void caster_event_set(void *h)
{
    xEventGroupSetBits((EventGroupHandle_t)h, CASTER_EVENT_BIT);
}

void caster_event_clear(void *h)
{
    xEventGroupClearBits((EventGroupHandle_t)h, CASTER_EVENT_BIT);
}

void caster_event_wait(void *h)
{
    // clear-on-exit = false, wait-for-all = true, block forever.
    xEventGroupWaitBits((EventGroupHandle_t)h, CASTER_EVENT_BIT,
                        pdFALSE, pdTRUE, portMAX_DELAY);
}

// ── binary semaphore (thread join) ───────────────────────────────────────────

void *caster_sem_binary_create(void)
{
    return (void *)xSemaphoreCreateBinary();
}

void caster_sem_give(void *h)
{
    xSemaphoreGive((SemaphoreHandle_t)h);
}

void caster_sem_take_block(void *h)
{
    xSemaphoreTake((SemaphoreHandle_t)h, portMAX_DELAY);
}

void caster_sem_delete(void *h)
{
    vSemaphoreDelete((SemaphoreHandle_t)h);
}

// ── task ─────────────────────────────────────────────────────────────────────

int caster_task_create(void (*entry)(void *), void *arg,
                       unsigned stack_bytes, unsigned prio)
{
    // NOTE: ESP-IDF's xTaskCreate takes the stack depth in BYTES (unlike vanilla
    // FreeRTOS, which counts StackType_t words) — pass stack_bytes straight.
    BaseType_t ok = xTaskCreate(entry, "caster", stack_bytes, arg,
                                (UBaseType_t)prio, NULL);
    return (ok == pdPASS) ? 0 : -1;
}

void caster_task_delete_self(void)
{
    vTaskDelete(NULL);
}
