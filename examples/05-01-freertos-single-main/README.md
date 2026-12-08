# 05-01 FreeRTOS 任务、队列与任务通知（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 05 课的**单文件实现**：通过板载 BOOT 按键和红色 LED 演示三种 FreeRTOS 基础能力。

- `key_task` 轮询 GPIO0，把带时间戳的事件写入队列；
- `led_task` 阻塞等待队列，收到事件后翻转 GPIO1 红色 LED；
- `status_task` 阻塞等待任务通知，按 300ms 合批窗口统计已处理事件数。

全部代码在 `main/main.c`，按六段组织，方便一屏读完：

| 段 | 内容 | BSP 分层版中的位置 |
| --- | --- | --- |
| ① | 硬件与参数配置 | 各文件顶部 |
| ② | 按键扫描（`key_init()` / `key_scan()`） | `components/BSP/KEY/key.c` |
| ③ | LED 控制（`led_init()` / `led_set()`） | `components/BSP/LED/led.c` |
| ④ | 事件结构与队列/任务句柄 | `main/main.c` |
| ⑤ | 三个任务 | `main/main.c` |
| ⑥ | `app_main()` 入口 | `main/main.c` |

与 [BSP 分层版](../05-freertos-task-queue-notify/) 逻辑完全相同（两者固件大小一致，均为 `0x2fa80` 字节），区别只是实现位置。

```bash
# 每个新终端先激活 ESP-IDF。
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"

# 在本工程根目录首次设置目标并编译。
idf.py set-target esp32s3
idf.py build

# 将端口替换为插入开发板后新出现的实际串口（Linux: ttyACM*/ttyUSB*，macOS: cu.*）。
idf.py -p /dev/ttyACM0 flash monitor
```

按 `Ctrl+]` 退出串口监视器。烧录前先关闭其他占用串口的程序，否则会报 `device reports readiness to read but returned no data`。GPIO0 同时是启动配置引脚；上电或复位时一直按住 BOOT，芯片可能进入下载模式。

## 验收清单

1. 启动后出现 `Ready: press BOOT to send an event`，红色 LED 初始熄灭；
2. 短按 BOOT 一次，只出现一条 `queue event`，LED 翻转一次；
3. 随后出现 `notification`，`total` 每次恰好增加 1；
4. 一直按住 BOOT 不会重复触发；松开后再次按下才会产生下一条；
5. 空闲时串口零输出，说明消费者任务处于 Blocked 状态而非忙循环；
6. 快速连按两次（间隔小于 300ms），出现 `received=2`（或更多）且 `total` 准确累加。

预期日志（`t` 为毫秒）：

```text
I (...) freertos_demo: queue event: t=12340ms, LED on
I (...) freertos_demo: notification: received=1, total=1
I (...) freertos_demo: queue event: t=13579ms, LED off
I (...) freertos_demo: notification: received=1, total=2
```

## 验证状态

- 编译、烧录、启动已在本机实板通过：ESP-IDF v5.5.4、`/dev/ttyACM0`（片内 USB-Serial/JTAG）、固件 `0x2fa80` 字节、应用分区剩余 81%；启动日志确认 `Project name: 05-01-freertos-single-main` 与 `Ready: press BOOT to send an event`。
- 同一套逻辑在 BSP 分层版上已完成 6 项人工验收（单按 `received=1`；按住 5 秒仅 1 条事件；空闲零输出；连按出现 `received=2, 2, 2, 3, 2`，`total` 对应 `2, 4, 6, 9, 11`）；本工程的按键部分可照验收清单复跑。

> 教学版省略了返回值检查。生产代码应在 `gpio_config()`、`xQueueCreate()`、`xTaskCreate()` 等调用处判断返回值，让初始化失败立刻暴露，而不是带着半初始化状态继续跑。
