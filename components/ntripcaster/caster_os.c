// caster_os.c — FreeRTOS/esp_timer implementation of the OS half of the Zig
// caster's C shim (see caster_shim.h). The Zig lib (src/os_lwip.zig) externs
// these; this is the IDF-GCC-compiled backing. Opaque handles are the raw
// FreeRTOS handles cast to void* — the Zig side never inspects them.

#include "caster_shim.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"
#include "esp_timer.h"

// ── time / sleep ─────────────────────────────────────────────────────────────
int64_t caster_time_us(void) {
    return esp_timer_get_time();          // monotonic µs since boot
}

void caster_sleep_ns(uint64_t ns) {
    if (ns == 0) { taskYIELD(); return; }
    TickType_t ticks = pdMS_TO_TICKS(ns / 1000000ULL);
    if (ticks == 0) ticks = 1;            // never busy-spin; round sub-tick up
    vTaskDelay(ticks);
}

// ── mutex ────────────────────────────────────────────────────────────────────
void *caster_mutex_create(void)      { return (void *)xSemaphoreCreateMutex(); }
void  caster_mutex_lock(void *h)     { xSemaphoreTake((SemaphoreHandle_t)h, portMAX_DELAY); }
void  caster_mutex_unlock(void *h)   { xSemaphoreGive((SemaphoreHandle_t)h); }

// ── manual-reset event (EventGroup bit0; wait does NOT clear) ─────────────────
#define CASTER_EVENT_BIT (1u << 0)

void *caster_event_create(void)      { return (void *)xEventGroupCreate(); }
void  caster_event_set(void *h)      { xEventGroupSetBits((EventGroupHandle_t)h, CASTER_EVENT_BIT); }
void  caster_event_clear(void *h)    { xEventGroupClearBits((EventGroupHandle_t)h, CASTER_EVENT_BIT); }
void  caster_event_wait(void *h) {
    xEventGroupWaitBits((EventGroupHandle_t)h, CASTER_EVENT_BIT,
                        pdFALSE /* do not clear on exit → manual reset */,
                        pdTRUE  /* wait for all (single) bits */,
                        portMAX_DELAY);
}

// ── binary semaphore (created empty) ─────────────────────────────────────────
void *caster_sem_binary_create(void) { return (void *)xSemaphoreCreateBinary(); }
void  caster_sem_give(void *h)       { xSemaphoreGive((SemaphoreHandle_t)h); }
void  caster_sem_take_block(void *h) { xSemaphoreTake((SemaphoreHandle_t)h, portMAX_DELAY); }
void  caster_sem_delete(void *h)     { vSemaphoreDelete((SemaphoreHandle_t)h); }

// ── tasks ────────────────────────────────────────────────────────────────────
int caster_task_create(void (*entry)(void *), void *arg,
                       unsigned int stack_bytes, unsigned int prio) {
    // ESP-IDF xTaskCreate: usStackDepth is in BYTES. 0 => success (Zig: !=0 fail).
    BaseType_t r = xTaskCreate((TaskFunction_t)entry, "caster", stack_bytes,
                               arg, (UBaseType_t)prio, NULL);
    return (r == pdPASS) ? 0 : -1;
}

void caster_task_delete_self(void) {
    vTaskDelete(NULL);
}
