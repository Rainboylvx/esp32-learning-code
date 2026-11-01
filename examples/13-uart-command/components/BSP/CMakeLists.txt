# UART 和板载 LED 引脚由 BSP 管理；应用只处理命令。
idf_component_register(SRCS "UART/serial.c" INCLUDE_DIRS "UART"
    PRIV_REQUIRES esp_driver_uart esp_driver_gpio)
