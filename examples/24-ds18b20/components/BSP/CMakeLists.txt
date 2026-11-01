# 公开头文件包含驱动类型，因此相关依赖用 REQUIRES 导出给 main。
idf_component_register(SRCS "ONEWIRE/onewire.c"
    INCLUDE_DIRS "ONEWIRE"
    REQUIRES esp_timer esp_driver_gpio esp_rom)
