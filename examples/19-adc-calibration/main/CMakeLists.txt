# 应用依赖 BSP，不直接操作 ADC 句柄。
idf_component_register(SRCS "main.c" INCLUDE_DIRS "." PRIV_REQUIRES BSP)
