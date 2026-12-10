# 单文件工程：故障开关用 main.c 顶部的 WDT_FAULT_DEMO 宏，
# 所以不再需要 Kconfig.projbuild，main 只依赖 TWDT、计时和 FreeRTOS。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_system esp_timer freertos)
