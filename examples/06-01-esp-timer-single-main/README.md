# 06-01 esp_timer 周期任务（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 06 课的**单文件实现**：`esp_timer` 每隔 1 秒触发一次回调，回调只给 LED 任务发任务通知；LED 任务被唤醒后翻转 GPIO1 红色 LED，并打印实际处理间隔。

全部代码在 `main/main.c`，按五段组织：

| 段 | 内容 | BSP 分层版中的位置 |
| --- | --- | --- |
| ① | 硬件与参数配置（`LED_GPIO`、`LED_PERIOD_US`、栈与优先级） | `components/BSP/LED/led.c` + `main/main.c` 顶部 |
| ② | LED 控制（`led_init()` / `led_set()`） | `components/BSP/LED/led.c` |
| ③ | `periodic_timer_callback()`：只调用 `xTaskNotifyGive()` | `main/main.c` |
| ④ | `led_task()`：按 `expirations` 逐次翻转并统计间隔 | `main/main.c` |
| ⑤ | `app_main()`：建任务 → 创建定时器 → 启动周期 | `main/main.c` |

与 [BSP 分层版](../06-esp-timer-periodic-led/) 逻辑完全相同，区别只是 LED 的 GPIO 细节内联在 `main.c` 中。

```bash
# 每个新终端先激活 ESP-IDF。
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"

# 在本工程根目录首次设置目标并编译。
idf.py set-target esp32s3
idf.py build

# 将端口替换为插入开发板后新出现的实际串口（Linux: ttyACM*/ttyUSB*，macOS: cu.*）。
idf.py -p /dev/ttyACM0 flash monitor
```

按 `Ctrl+]` 退出串口监视器。烧录前先关闭其他占用串口的程序。

## 验收清单

1. 启动后红色 LED 初始熄灭；
2. 约 1 秒后点亮，再过约 1 秒熄灭（完整亮灭周期约 2 秒）；
3. 串口每秒输出一条日志，`total` 连续递增，`app_main()` 返回不会停止定时器；
4. `handled` 持续为 `1`，没有周期事件积压；
5. `elapsed` 接近 `1000000 us`，允许少量软件调度误差。

## 实板记录

- 目标板：正点原子 DNESP32S3（ESP32-S3-WROOM-1-N16R8），工具链 ESP-IDF v5.5.4，端口 `/dev/ttyACM0`（片内 USB-Serial/JTAG）。
- `idf.py build` 通过，固件 `0x30140` 字节，应用分区剩余 81%；三块镜像烧录后哈希校验全部通过。
- 启动日志确认 `ESP-IDF: v5.5.4`、`Started periodic timer: period=1000000 us`、`main_task: Returned from app_main()`。
- 连续观察 11 次周期事件：`handled` 恒为 `1`，`total` 从 1 递增到 11，`elapsed` 落在 `999985 ~ 1000087 us`，LED 状态严格交替。5 项验收全部通过。

```text
I (166) app_init: Project name:     06-01-esp-timer-single-main
I (185) app_init: ESP-IDF:          v5.5.4
I (258) esp_timer_demo: Started periodic timer: period=1000000 us
I (258) main_task: Returned from app_main()
I (1258) esp_timer_demo: handled=1, total=1, elapsed=1000087 us, LED on
I (2258) esp_timer_demo: handled=1, total=2, elapsed=999985 us, LED off
I (3258) esp_timer_demo: handled=1, total=3, elapsed=1000000 us, LED on
I (4258) esp_timer_demo: handled=1, total=4, elapsed=1000000 us, LED off
```

> 教学版省略了返回值检查。生产代码应在 `gpio_config()`、`xTaskCreate()`、`esp_timer_create()`、`esp_timer_start_periodic()` 等调用处判断返回值，让初始化失败立刻暴露，而不是带着半初始化状态继续跑。
