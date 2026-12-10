set(camera_board_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../31-camera-first-frame/main")

idf_component_register(SRCS "main.c" "spi_lcd.c" "${camera_board_dir}/camera_board.c"
                       INCLUDE_DIRS "${camera_board_dir}"
                       PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_spi esp_lcd esp_timer)
