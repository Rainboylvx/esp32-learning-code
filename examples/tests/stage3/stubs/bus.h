#pragma once
#include <stdint.h>
#include <stddef.h>
typedef int esp_err_t;
typedef void *i2c_master_bus_handle_t;
typedef void *i2c_master_dev_handle_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_ARG 1
#define ESP_RETURN_ON_ERROR(expr,tag,msg) do { int e=(expr); if(e) return e; } while(0)
int bus_device(void *,uint8_t,void **);
int reg_read(void *,uint8_t,void *,size_t);
int i2c_master_transmit(void *,const uint8_t *,size_t,int);
int i2c_master_probe(void *,uint16_t,int);
