# 公开头文件包含驱动类型，因此相关依赖用 REQUIRES 导出给 main。
idf_component_register(SRCS "DHT/dht.c"
    INCLUDE_DIRS "DHT"
    REQUIRES esp_timer esp_driver_gpio esp_rom)
