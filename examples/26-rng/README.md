# 26 · RNG：生成随机数并理解随机性的用途

配套文章在 hugo-blog/content/esp32/26-rng.md。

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
