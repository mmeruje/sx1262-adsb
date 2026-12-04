if(NOT CMAKE_SCRIPT_MODE_FILE)
    include(../models/assets.cmake)
endif()
if(CONFIG_BOARD_CARDPUTER_ADV)
    set(board_srcs display_st7789.c i2c_bus.c keyboard.c)
else()
    set(board_srcs display_ssd1306.c)
endif()
idf_component_register(SRCS app.c radio.c radio_esp.c sampler.c decoder.c display.c ${board_srcs}
    history.c cpr.c storage.c observation.c tuning.c launcher.c feed.c net_feed.c "${assets}"
    INCLUDE_DIRS "."
    PRIV_REQUIRES driver esp_timer esp_psram spiffs json nvs_flash esp_lcd app_update
                  esp_wifi esp_netif esp_event lwip)
