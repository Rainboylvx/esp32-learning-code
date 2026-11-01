# 公开头文件包含驱动类型，因此相关依赖用 REQUIRES 导出给 main。
idf_component_register(SRCS "BUS/bus.c" "EXIO/exio.c"
    INCLUDE_DIRS "BUS" "EXIO"
    REQUIRES esp_timer esp_driver_i2c)
