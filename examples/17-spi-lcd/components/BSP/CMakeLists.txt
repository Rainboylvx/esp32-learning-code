# 公开头文件包含驱动类型，因此相关依赖用 REQUIRES 导出给 main。
idf_component_register(SRCS "BUS/bus.c" "EXIO/exio.c" "LCD/lcd.c"
    INCLUDE_DIRS "BUS" "EXIO" "LCD"
    REQUIRES esp_timer esp_driver_i2c esp_driver_spi esp_driver_gpio)
