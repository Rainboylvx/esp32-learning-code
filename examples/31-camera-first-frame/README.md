# 31 · 摄像头：采集第一帧图像

本例使用 DNESP32S3 的 P2 摄像头接口，支持带板载时钟的兼容 DVP 模块。程序初始化后打印传感器 PID，每秒采集一帧 QVGA JPEG。通过 ESP32-S3 原生 USB 串口发送 `p`，可以把新采集的一帧保存到电脑。

## 连接

- 断电后确认模块与 P2 的 2×9 针脚定义匹配，并对准 1 脚。
- 拔下接在 P1 `GPIO4/5` 的 OLED。P2 的 `D0/D1` 使用同一对 GPIO。
- 用开发板的原生 USB Serial/JTAG 口连接电脑。本机对应 `/dev/ttyACM0`。

## 编译、烧录与拍照

从仓库根目录进入工程。以下是本机的 ESP-IDF v5.5.4 环境。

```sh
cd examples/31-camera-first-frame
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"
export PATH="$IDF_PATH/tools:$PATH"
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

串口显示 `camera ready` 后，可以看到分辨率、JPEG 长度和起止标记检查。按 `Ctrl+]` 退出串口监视，再用 ESP-IDF 环境中的 Python 运行导出脚本。脚本使用 `pyserial`。

```sh
python capture.py /dev/ttyACM0 first-frame.jpg
```

打开 `first-frame.jpg`，确认图像可解码且尺寸为 320×240。

实板记录：ESP-IDF v5.5.4 烧录通过，P2 上的模块识别为 OV5640（`PID=0x5640`，SCCB 7 位地址 `0x3C`）。连续取帧通过，两张通过原生 USB 串口保存的 JPEG 均能完整解码。

## 源码

- `main/camera_board.c` 通过 I²C0 上的 XL9555 控制 P2 的待机和复位引脚，仅修改这两个位。
- `main/main.c` 把 SCCB 和 DVP 引脚交给 `esp32-camera`，采集一帧并归还帧缓冲。收到 `p` 时通过串口发送带长度的 Base64 文本。
- `capture.py` 发送拍照命令，读取 JPEG 记录，检查长度及起止标记并保存原始 JPEG 字节。
