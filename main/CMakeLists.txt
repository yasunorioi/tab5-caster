idf_component_register(
    SRCS
        "app_main.c"
        "usb_cdc_source.c"
        "nmea_source.c"
        "mosaic_config.c"
        "rtcm_sink.c"
        "rtcm_monitor.c"
        "debug_console.c"
        "net_mdns.c"
        "wifi_sta.c"
        "upstream.c"
        "backlight.c"
        "touch.c"
        "status_screen.c"
        "gnss_view.c"
        "web_server.c"
    INCLUDE_DIRS "."
    REQUIRES console esp_timer mdns esp_driver_i2c ntripcaster esp_netif esp_event
             esp_wifi esp_wifi_remote nvs_flash lwip esp_http_server mbedtls
             esp_lcd esp_lcd_ili9881c esp_driver_ledc esp_lvgl_port esp_mm
             tab5-board
)
