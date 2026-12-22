if(NOT IDF_TARGET STREQUAL "esp32" AND NOT IDF_TARGET STREQUAL "esp32s3")
    message(FATAL_ERROR "No receiver for ${IDF_TARGET}. Supported targets: esp32, esp32s3")
endif()

idf_component_register(
    SRCS "main.c" "rf/snapshot_${IDF_TARGET}.c" "rf/demo.c" "dsp/spectrum.c" "dsp/signals.c"
         "rec/recorder.c"
    INCLUDE_DIRS "rf" "dsp" "rec"
    EMBED_TXTFILES "web/index.html"
    EMBED_FILES "../branding/website/fonts/Saira.woff2" "../branding/website/fonts/SairaWide.woff2"
    PRIV_REQUIRES esp_wifi esp_event esp_netif esp_http_server esp_timer esp_hw_support esp_partition nvs_flash)

# Fail the build if the program grows into the capture memory.
target_link_options(${COMPONENT_LIB} INTERFACE
    "-T${CMAKE_CURRENT_LIST_DIR}/rf/sram_guard_${IDF_TARGET}.ld")
