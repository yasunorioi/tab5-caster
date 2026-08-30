# tab5-caster — board-agnostic core + one board layer selected by target.
#
#   esp32p4  → M5Stack Tab5          (board_tab5.c, USB-host Mosaic link, DSI LVGL)
#   esp32s3  → M5Stack PaperColor C151 (board_c151.c, UART Mosaic link, e-paper) [Phase 1+]
#
# Adding the C151 = filling in the esp32s3 branch below, not touching COMMON_SRCS.

# ── Board-agnostic core ────────────────────────────────────────────────────
# Portable app + network + caster glue. Nothing here talks to a specific panel,
# radio, or transport directly.
# The command/stream path is behind the mosaic_link seam (mosaic_link.h), so
# mosaic_config is transport-agnostic. NOTE: status_screen/gnss_view/web_server
# still read the USB-specific status (usb_cdc_source.h) for the diagnostics UI;
# they're seam'd when the C151 status UI lands. Today only esp32p4 is built.
set(COMMON_SRCS
    "app_main.c"
    "rtcm_sink.c"
    "rtcm_monitor.c"
    "mosaic_config.c"
    "debug_console.c"
    "net_mdns.c"
    "wifi_sta.c"
    "upstream.c"
    "status_screen.c"
    "gnss_view.c"
    "web_server.c"
)

set(COMMON_REQUIRES
    console esp_timer mdns esp_driver_i2c ntripcaster esp_netif esp_event
    esp_wifi nvs_flash lwip esp_http_server mbedtls esp_mm
)

# ── Board layer (exactly one, by target) ───────────────────────────────────
if(IDF_TARGET STREQUAL "esp32p4")          # M5Stack Tab5
    set(BOARD_SRCS
        "board_tab5.c"
        "usb_cdc_source.c"             # mosaic_link impl: USB-host CDC-ACM (sweep+latch)
        "nmea_source.c"
        "display.c"                    # MIPI-DSI ILI9881C/ST7123 + LVGL
        "backlight.c"
        "touch.c"
        "tab5_ili9881c_init.c"
        "esp_lcd_st7123.c"
        "tab5_st7123_init.c"
    )
    set(BOARD_REQUIRES
        esp_wifi_remote               # WiFi via onboard C6 (ESP-Hosted/SDIO)
        esp_lcd esp_lcd_ili9881c esp_driver_ledc esp_lvgl_port
    )
elseif(IDF_TARGET STREQUAL "esp32s3")      # M5Stack PaperColor C151 — Phase 1+
    set(BOARD_SRCS
        # board_c151.c
        # mosaic_link_uart.c           # Mosaic link: UART/RS232
        # display_epaper.c             # E Ink Spectra6 via M5GFX + LVGL
        # input_buttons.c
    )
    set(BOARD_REQUIRES)
else()
    message(FATAL_ERROR "Unsupported target: no board layer for ${IDF_TARGET}")
endif()

idf_component_register(
    SRCS       ${COMMON_SRCS} ${BOARD_SRCS}
    INCLUDE_DIRS "."
    REQUIRES   ${COMMON_REQUIRES} ${BOARD_REQUIRES}
)
