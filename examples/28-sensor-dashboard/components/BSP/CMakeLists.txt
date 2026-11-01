# 每个传感器一个子目录，引脚与寄存器细节都留在各自 .c 里；
# main 只调用 light_* / motion_* / chip_temp_* / oled_* / exio_*。
idf_component_register(SRCS "BUS/bus.c" "EXIO/exio.c" "OLED/oled.c"
                            "AP3216C/ap3216c.c" "QMA6100P/qma6100p.c" "TEMP/temp.c"
    INCLUDE_DIRS "BUS" "EXIO" "OLED" "AP3216C" "QMA6100P" "TEMP"
    PRIV_REQUIRES esp_driver_i2c esp_driver_gpio esp_driver_tsens freertos)
