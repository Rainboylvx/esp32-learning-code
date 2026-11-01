# 日志格式化浮点、main 里的 200 ms 节拍靠 FreeRTOS；BSP 公开头文件里的
# i2c_master_bus_handle_t 让 main 也直接依赖 I2C 驱动。
idf_component_register(SRCS "main.c" INCLUDE_DIRS "."
    PRIV_REQUIRES esp_timer esp_driver_i2c freertos BSP)
