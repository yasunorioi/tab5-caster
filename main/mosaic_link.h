// mosaic_link.h — transport seam to the Septentrio mosaic receiver.
//
// This is the board-agnostic contract the rest of the firmware uses to reach
// the receiver. Exactly one implementation is compiled, chosen by target in
// main/CMakeLists.txt:
//
//   usb_cdc_source.c     (ESP32-P4 / Tab5)   — USB-host CDC-ACM: sweeps the
//                                               Mosaic's COMs, CRC-latches the
//                                               one streaming RTCM3.
//   mosaic_link_uart.c   (ESP32-S3 / C151)   — UART/RS232 to a fixed COM. [Phase 2]
//
// The contract is deliberately small — the two things a receiver link must do
// for this box:
//   1. STREAM   RTCM3 bytes into rtcm_sink (+ read NMEA/GSV for the GNSS view).
//   2. COMMAND  send a Septentrio ASCII command and capture the reply, for
//               boot-time self-provisioning (mosaic_config) and the `mosaic`
//               console/web passthrough.
//
// USB-specific diagnostics (VID/PID, per-interface topology, sweep state) are
// NOT part of this seam — they stay in usb_cdc_source.h as the P4 impl's own
// surface (the `usb` console command, the liveness log). The UART impl exposes
// its own equivalents.

#pragma once

#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"

// Bring up the receiver link. Starts streaming RTCM3 into rtcm_sink and begins
// reading NMEA (GGA+GSV) for the GNSS view. Returns once the transport is
// installed; device attach / first bytes are asynchronous. rtcm_sink_init()
// must have run first. On P4 this installs the USB host + CDC-ACM and starts
// the NMEA reader; on S3 it opens the UART(s).
esp_err_t mosaic_link_start(void);

// Send an ASCII Septentrio command to the receiver and collect its reply. A
// CR/LF is appended. Bytes arriving while the command is in flight are captured
// into `reply` (NUL-terminated, truncated to reply_max-1); capture ends after a
// short silence or when `reply` fills. `reply_len` (may be NULL) receives the
// byte count — use it, not strlen(reply), since a port that also streams RTCM3
// can tee binary bytes (incl. NUL) into the reply.
//   ESP_ERR_INVALID_STATE — the command channel isn't open yet.
esp_err_t mosaic_link_send_command(const char *cmd, char *reply, size_t reply_max,
                                   size_t *reply_len, uint32_t timeout_ms);
