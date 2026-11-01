# main 组件：app_main 所在处。依赖只在组件内部使用，故用 PRIV_REQUIRES。
# BSP 由 components/BSP 提供，其中包含 LED 与 KEY 两个子模块。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES BSP freertos)
