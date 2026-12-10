# 07-01 GPTimer 周期报警（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 07 课的**单文件实现**：GPTimer 以 1 MHz 计数，计数到 `1000000` 报警一次（即 1 秒），报警回调运行在 ISR 中，只给接收任务发一次任务通知；`app_main()` 被唤醒后翻转 GPIO1 红色 LED，并打印累计报警次数与实际处理间隔。

全部代码在 `main/main.c`，按五段组织：

| 段 | 内容 | BSP 分层版中的位置 |
| --- | --- | --- |
| ① | 硬件与参数配置（`LED_GPIO`、`TICK_RESOLUTION_HZ`、`TICK_ALARM_COUNT`） | `components/BSP/LED/led.c` + `components/BSP/TICK/tick.c` 顶部 |
| ② | LED 控制（`led_init()` / `led_set()`） | `components/BSP/LED/led.c` |
| ③ | `on_alarm()`：ISR 里只调 `vTaskNotifyGiveFromISR()` | `components/BSP/TICK/tick.c` |
| ④ | `tick_start()`：创建 → 注册回调 → 设置报警 → 使能启动 | `components/BSP/TICK/tick.c` |
| ⑤ | `app_main()`：拿当前任务句柄当收件人，阻塞等通知并翻转 LED | `main/main.c` |

与 [BSP 分层版](../07-gptimer-periodic-led/) 逻辑完全相同，区别只是 LED 与 GPTimer 的细节内联在 `main.c` 中。

```bash
# 每个新终端先激活 ESP-IDF。
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"

# 在本工程根目录首次设置目标并编译。
idf.py set-target esp32s3
idf.py build

# 将端口替换为插入开发板后新出现的实际串口（Linux: ttyACM* / ttyUSB*，macOS: cu.*）。
idf.py -p /dev/ttyACM0 flash monitor
```

按 `Ctrl+]` 退出串口监视器。烧录前先关闭其他占用串口的程序。

## 验收清单

1. LED 初始熄灭，之后约每秒翻转一次，完整亮灭周期约两秒；
2. 串口每秒输出一条 `gptimer:` 日志，`alarms` 持续为 `1`（没有通知积压）；
3. `task interval` 在 `1000000 us` 附近，抖动来自中断响应与任务调度；
4. 把 `TICK_ALARM_COUNT` 改成 `250000`，LED 应约每 `250 ms` 翻转一次。

## 与 `esp_timer` 版本（06-01）的区别

| 项目 | 06-01 `esp_timer` | 07-01 GPTimer |
| --- | --- | --- |
| 周期定义 | 微秒参数，软件维护时间线 | 计数值 + 分辨率，硬件自动重载 |
| 回调上下文 | 默认 `ESP_TIMER_TASK`，公共高优先级任务 | ISR，只能用 `...FromISR` 接口 |
| 通知函数 | `xTaskNotifyGive()` | `vTaskNotifyGiveFromISR()` |
| 回调返回值 | 无 | 返回 `woken`，由驱动请求任务切换 |

> 教学版沿用文章写法，省略了 `gptimer_*` 系列和 `gpio_config()` 的返回值检查。生产代码应逐个判断 `esp_err_t`，让初始化失败立刻暴露。
