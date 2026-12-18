file(GLOB APP_SRCS "*.c" "apps/*.c" "fonts/*.c")

idf_component_register(
    SRCS ${APP_SRCS}
    INCLUDE_DIRS "." "apps"
    REQUIRES esp_lcd esp_driver_spi esp_driver_gpio esp_driver_ledc esp_driver_i2c esp_adc esp_wifi esp_netif
             esp_event nvs_flash esp_timer fatfs sdmmc esp_driver_sdspi app_update esp_app_format
             esp_http_client esp_partition mbedtls spi_flash bootloader_support lua)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-missing-field-initializers -Wno-format-truncation)
