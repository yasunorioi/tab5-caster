// usb_cdc_source.h — USB-specific diagnostics for the ESP32-P4 / Tab5 impl of
// the mosaic_link seam. The board-agnostic entry points (mosaic_link_start /
// mosaic_link_send_command) live in mosaic_link.h; this header exposes only the
// USB-flavoured status used by the `usb` console command, the liveness log, and
// the status UI.
//
// usb_cdc_source.c brings up the ESP32-P4 USB2.0 OTG in Host mode, opens the
// Mosaic's virtual COM (CDC-ACM), and forwards every received byte into
// rtcm_sink. The Mosaic is a COMPOSITE device (several CDC-ACM ports + a USB
// network interface); we bind the ONE CDC interface streaming RTCM3.

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

// Compact per-interface topology summary, filled at attach by walking the
// active config descriptor. Rendered into the periodic liveness line so the
// full interface tree survives the USB-Serial-JTAG console dropping one-shots.
#define USB_TOPO_MAX 112

// Snapshot of USB state for the `usb` console command.
typedef struct {
    bool     host_installed;   // usb_host_install() done
    bool     device_attached;  // some CDC device enumerated
    bool     cdc_open;         // the streaming interface is open
    uint16_t vid;              // last attached device (0 if none)
    uint16_t pid;
    uint8_t  num_interfaces;   // alt-setting-0 interfaces in the active config
    char     topo[USB_TOPO_MAX]; // "N:class/sub" per itf, e.g. "0:02/02 1:0a/00"
    uint8_t  cur_itf;          // currently-open comm interface (0xFF = none)
    uint8_t  stream_itf;       // interface that actually streamed (0xFF = none yet)
} usb_cdc_status_t;

void usb_cdc_source_status(usb_cdc_status_t *out);
