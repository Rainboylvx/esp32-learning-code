# 16 · I²C OLED：从 HELLO 到会动的桌面时钟

配套文章在 `hugo-blog/content/esp32/16-i2c-oled.md`。

DNESP32S3 V1.2 默认接四针 SSD1306（128×64，地址 `0x3C`）：

- `SCL` 接 `P1` 第 1 脚 `IO4`，`SDA` 接 `P1` 第 2 脚 `IO5`。
- `VCC` 接 `VOUT1` 的 `3.3V` 排，`GND` 接 `VOUT1` 的 `GND` 排。

之前若接过 `P2` 的 `SCL/SDA` 孔，在 `DNESP32S3 V1.2 pin map` 把 SDA 改回 `5`、SCL 改回 `4`。使用教材的 16 针模块时，在 `Lesson hardware` 中关闭四针选项，并按文章中的教材接线配置 D/C 和复位。

在本工程目录运行，串口按实际设备替换：

```bash
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"
export PATH="$IDF_PATH/tools:$PATH"
idf.py menuconfig
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

在 `OLED tutorial → Tutorial step (1-6)` 中选步骤，默认是 1。

1. 用 5×7 字模放大 4 倍显示 `HELLO`（116×28，居中）。
2. 用实心圆“挖空心”得到粗轮廓，再用实心圆和圆弧画五官，得到 `56×56` 的笑脸（不再是点阵）。
3. 每秒切换笑脸、眨眼、闭眼。
4. 短按 BOOT 暂停表情，再按继续，左上角显示 `RUNNING`/`PAUSED`。
5. 从 `08:00:00` 开始走时，暂停表情时仍然走时。脸自动缩到 `42×42` 给顶部时钟让位。
6. 底部的小球每约 200 ms 移动一步，碰壁反弹。BOOT 同时暂停表情和小球。脸再缩到 `34×34` 给小球留跑道。

## 代码结构

```text
main/main.c           六步画面、按键消抖、时钟和运动
components/BSP/BUS/    I2C 主总线与寄存器读写封装
components/BSP/EXIO/   XL9555：教材 16 针模块的复位脚
components/BSP/OLED/   SSD1306：3×5 小字模 + 5×7 大字模、圆/盘/弧图元、居中辅助、差异页刷新
```

首帧发送成功后，串口会打印 `first frame sent to SSD1306`。第 3 步起可核对 `face`，第 5 步起可核对 `clock`，第 6 步还能看到 `ball_x`。若初始化或刷新失败，串口会打印错误并停止演示。
