# 27 · QMA6100P：读取三轴加速度并识别姿态

配套文章在 hugo-blog/content/esp32/27-qma6100p.md。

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
main/main.c                 业务：标定零偏 -> 算 roll/pitch -> 判 TILTED/LEVEL
components/BSP/BUS/         I2C 总线：建总线、挂设备、按寄存器收发
components/BSP/QMA6100P/    加速度计：上电序列、量程与解码
```

上电后 3 秒要保持板子静止、+Z 朝上：这 100 次读数就是零偏基准，之后每 200 ms 打一行
`g=(x,y,z) roll pitch LEVEL|TILTED`（TAG 为 `qma`）。

> 教学版省略了返回值检查。生产代码应在 `bus_init()`、`motion_open()`、`motion_reset()` 等调用外加上 `ESP_ERROR_CHECK()`，让初始化失败立刻暴露而不是带着半初始化状态继续跑。
