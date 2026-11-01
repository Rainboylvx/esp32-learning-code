# 14 · I²C 总线与 EXIO：扩展更多 GPIO

配套文章在 hugo-blog/content/esp32/14-i2c-xl9555.md。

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
main/main.c            业务：扫总线、读 KEY0、控蜂鸣器
components/BSP/BUS/    I2C 主总线与寄存器读写封装
components/BSP/EXIO/   XL9555 16 位扩展 IO，带掩码的位操作
```

> 教学版省略了返回值检查。生产代码应在 `bus_init()`、`exio_init()`、`exio_output()` 等调用外加上 `ESP_ERROR_CHECK()`，让初始化失败立刻暴露而不是带着半初始化状态继续跑。
