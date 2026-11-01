# 加速度计跑在总线 0 上；浮点日志与 atan2f 由 main 负责，BSP 只需 I2C 驱动。
idf_component_register(SRCS "BUS/bus.c" "QMA6100P/qma6100p.c"
    INCLUDE_DIRS "BUS" "QMA6100P"
    PRIV_REQUIRES esp_driver_i2c)
