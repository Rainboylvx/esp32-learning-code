# ADC 初始化、平均与校准由同一模块拥有。
idf_component_register(SRCS "ADC/voltage.c" INCLUDE_DIRS "ADC" PRIV_REQUIRES esp_adc)
