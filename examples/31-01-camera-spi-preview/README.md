# OV5640 → SPI LCD 实时预览

DNESP32S3 通过 P2 采集 320×240 JPEG，解码为 RGB565，再通过 U2 刷到横放的 240×320 SPI 屏。工程复用第 31 课的 P2 配置，屏幕端使用 10 MHz SPI 和 16 行 DMA 缓冲。

## 上板

- OV5640 插 P2。第 16 课的 OLED 需要从 P1 `IO4/IO5` 拔下。
- 屏幕 `SCLK`、`SDA/MOSI`、`CS`、`RESET`、`DC` 分别接 U2 `SCK`、`SDA`、`CS`、`RST`、`WR`。P5 用跳帽短接 `IO_SEL` 和 `LCD_DC`。
- 屏幕 `3V3` 和 `GND` 接 VOUT1 的对应排针，`BLK` 按屏幕模块规格接背光。

## 编译和烧录

从代码仓库根目录执行以下命令。本机端口为 `/dev/ttyACM0`。

```sh
cd examples/31-01-camera-spi-preview
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"
export PATH="$IDF_PATH/tools:$PATH"
idf.py -p /dev/ttyACM0 flash monitor
```

上电先以 ST7789 初始化，短暂全屏显示红、绿、蓝，然后进入摄像头预览。若画面仍然白屏，运行时按住 BOOT 约半秒后松开，切换到 ILI9341 并重放三色测试。下一次按 BOOT 会切回 ST7789。

串口报告 SPI 发送完成的帧数和平均帧率。屏幕能显示三色、遮住镜头时画面随之变化，才算通过显示验收。

实板串口记录（ESP-IDF v5.5.4、ST7789 配置）显示三色测试帧已发送，OV5640 已识别，随后以约 4 帧/秒持续完成 320×240 的 RGB565 帧传输。屏幕显示效果需现场观察。
