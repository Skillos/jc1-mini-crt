# JC-1 Mini CRT: engine, platform and entry point in one component
set(ENGINE_DIR ${CMAKE_CURRENT_LIST_DIR}/../../engine)
set(PLAT_DIR   ${CMAKE_CURRENT_LIST_DIR}/../../platform/esp32)
set(UI_DIR     ${CMAKE_CURRENT_LIST_DIR}/../../ui)

set(ENGINE_SRCS
    ${ENGINE_DIR}/jc_reborn.c ${ENGINE_DIR}/utils.c ${ENGINE_DIR}/uncompress.c
    ${ENGINE_DIR}/resource.c ${ENGINE_DIR}/dump.c ${ENGINE_DIR}/story.c
    ${ENGINE_DIR}/walk.c ${ENGINE_DIR}/calcpath.c ${ENGINE_DIR}/ads.c
    ${ENGINE_DIR}/ttm.c ${ENGINE_DIR}/island.c ${ENGINE_DIR}/bench.c
    ${ENGINE_DIR}/graphics.c ${ENGINE_DIR}/sound.c ${ENGINE_DIR}/events.c
    ${ENGINE_DIR}/config.c)

idf_component_register(
    SRCS "main.c"
         ${PLAT_DIR}/board.c ${PLAT_DIR}/lcd.c ${PLAT_DIR}/audio.c
         ${PLAT_DIR}/rtc.c ${PLAT_DIR}/touch.c ${PLAT_DIR}/wifi.c ${PLAT_DIR}/web.c ${PLAT_DIR}/plat_esp32.c
         ${UI_DIR}/configpage.c ${UI_DIR}/settings.c ${UI_DIR}/sun.c
         ${UI_DIR}/gfx.c ${UI_DIR}/screens.c ${UI_DIR}/crt.c ${UI_DIR}/zones.c
         ${UI_DIR}/savers/aquarium.c ${UI_DIR}/savers/fire.c ${UI_DIR}/savers/lava.c
         ${UI_DIR}/savers/rain.c ${UI_DIR}/savers/pipes.c ${UI_DIR}/savers/stars.c
         ${UI_DIR}/savers/life.c ${UI_DIR}/savers/plasma.c ${UI_DIR}/savers/tunnel.c
         ${UI_DIR}/savers/nixie.c
         ${ENGINE_SRCS}
    EMBED_TXTFILES ${PLAT_DIR}/web_page.html
    INCLUDE_DIRS "." ${ENGINE_DIR} ${PLAT_DIR} ${UI_DIR}
    REQUIRES driver esp_lcd esp_timer fatfs sdmmc esp_driver_i2s esp_driver_i2c esp_driver_ledc esp_driver_spi esp_driver_sdmmc vfs
             esp_wifi esp_netif esp_event nvs_flash lwip esp_http_server)

# the engine's main() is called jc_main here, app_main() starts it
set_source_files_properties(${ENGINE_DIR}/jc_reborn.c PROPERTIES COMPILE_DEFINITIONS "main=jc_main")

# original jc_reborn code: do not treat warnings as errors
set_source_files_properties(${ENGINE_SRCS} PROPERTIES COMPILE_OPTIONS "-Wno-error;-Wno-format;-Wno-format-overflow;-Wno-maybe-uninitialized;-Wno-unused-result")
