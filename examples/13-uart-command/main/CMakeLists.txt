# 应用仅依赖 BSP 接口与单调时间。
idf_component_register(SRCS "main.c" INCLUDE_DIRS "." PRIV_REQUIRES BSP esp_timer)
