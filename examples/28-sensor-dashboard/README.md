# 28 · 阶段项目：多传感器采集与 OLED 仪表盘

配套文章在 hugo-blog/content/esp32/28-sensor-dashboard.md。

```bash
# 先激活本机 EIM 安装的 IDF；版本按实际环境调整。
source ~/.espressif/tools/activate_idf_v5.5.5.sh
# 在当前工程根目录执行，不能在整个 examples 目录执行。
idf.py set-target esp32s3
idf.py build
# 确认真实端口后再烧录，PORT 不要直接照抄。
PORT=/dev/ttyUSB0
idf.py -p "$PORT" flash monitor
```

硬件：DNESP32S3 V1.2，ESP-IDF v5.5.5。引脚和接线详见文章。
本地构建与实板验收分开记录；当前未声称外设或显示效果已经实板验证。

## 代码结构

```text
main/main.c              调度：每个传感器一个采样任务 -> 队列 -> 上报 + 刷屏
components/BSP/BUS/      I2C 总线：建总线、挂设备、按寄存器收发
components/BSP/AP3216C/  环境光 + 接近
components/BSP/QMA6100P/ 三轴加速度
components/BSP/TEMP/     片上温度
components/BSP/EXIO/     XL9555 扩展 IO（OLED 复位脚）
components/BSP/OLED/     SSD1306 帧缓冲、字模与整屏刷新
```

每个传感器一个 `sample_task`，把读数封成一条事件投进队列；`app_main` 的循环只负责消费事件、
每 2 秒打一行 `id= seen= status= x= age=`（TAG 为 `dashboard`）、每 200 ms 刷一次屏。
屏幕失联时每 1 秒重试一次初始化，期间其余传感器照常采样。
四针 SSD1306 不带外部复位，可在 `menuconfig` 打开 `CONFIG_LESSON_OLED_SIMPLE` 跳过 XL9555 复位。

> 教学版省略了返回值检查。生产代码应在 `bus_init()`、`motion_open()`、`chip_temp_init()`、`xQueueCreate()`、`xTaskCreate()` 等调用外加上 `ESP_ERROR_CHECK()`，让初始化失败立刻暴露而不是带着半初始化状态继续跑。
