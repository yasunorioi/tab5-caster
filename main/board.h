// board.h — board power/I2C seam. One impl per target:
//   esp32p4  M5Stack Tab5            — shared component tab5-board (board_power.h)
//   esp32s3  M5Stack PaperColor C151 — board_c151.c (Phase 1, not written yet)
//
// Every impl satisfies the same contract so app_main stays target-agnostic:
//   esp_err_t board_power_init(void);               // before mosaic_link_start()
//   esp_err_t board_usb_5v_en(bool en);             // no-op where VBUS isn't gated
//   i2c_master_bus_handle_t board_i2c_bus(void);    // NULL before init

#pragma once

#include "sdkconfig.h"

#if CONFIG_IDF_TARGET_ESP32P4
#include "board_power.h"   // tab5-board
#else
#error "board.h: no board layer for this target yet (see docs/board-abstraction.md)"
#endif
