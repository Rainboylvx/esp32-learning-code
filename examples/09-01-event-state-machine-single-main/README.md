# 09-01 按键事件驱动的 LED 状态机（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 09 课的**单文件实现**：BOOT 键每按下一次，LED 模式向前走一步（**熄灭 → 常亮 → 闪烁 → 熄灭**），按住不放只切换一次。

全部代码在 `main/main.c`，按五段组织。这一课的重点是**两个状态机串起来**，所以 ③ 和 ④ 故意紧挨着放，方便一屏对比：

| 段 | 内容 | BSP 分层版中的位置 |
| --- | --- | --- |
| ① | 硬件与参数（`LED_GPIO`、`BOOT_KEY_GPIO`、`DEBOUNCE_US`、`BLINK_HALF_PERIOD_US`、`POLL_PERIOD_MS`） | 两个 BSP 模块的 `.c` 顶部宏 |
| ② | LED 控制（`led_init()` / `led_set()`，含低电平点亮取反） | `components/BSP/LED/led.c` |
| ③ | **按键消抖状态机**（`key_init()` / `key_poll()` 的六个步骤，`s_press_allowed` 负责“只算一次”） | `components/BSP/KEY/key.c` |
| ④ | **模式状态机**（`mode_t`、`mode_next()`、`mode_led_on()`：由模式 + 进入时刻推导输出） | `main/main.c` |
| ⑤ | `app_main()`：10 ms 节拍里“收事件 → 转移 → 算输出 → 只写变化的电平” | `main/main.c` |

两个状态机的分工：

```text
③ 按键消抖：抖动电平 ──收敛──> 一次「按下」事件（bool）
                                    │
④ 模式状态机：OFF ──按下──> ON ──按下──> BLINK ──按下──> OFF
                                    │
                              由 mode + 进入时刻算 LED 亮灭
```

单文件版和 [BSP 分层版](../09-event-state-machine/) 的行为完全相同，区别只是把 `KEY`、`LED` 两个 BSP 模块内联进了 `main.c`：分层版看工程结构，单文件版看两段逻辑怎么衔接。

```bash
# 每个新终端先激活 ESP-IDF。
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"

# 在本工程根目录首次设置目标并编译。
idf.py set-target esp32s3
idf.py build

# 将端口替换为插入开发板后新出现的实际串口（Linux: ttyACM* / ttyUSB*，macOS: cu.*）。
idf.py -p /dev/ttyACM0 flash monitor
```

按 `Ctrl+]` 退出串口监视器。上电或复位时**松开** BOOT，等程序启动后再按。烧录前先关闭其他占用串口的程序。

## 验收清单

1. 上电后 LED 熄灭；
2. 每按一次 BOOT，模式前进一步，串口打印 `mode=1 (0=OFF, 1=ON, 2=BLINK)` 或 `mode=2 ...`；
3. 进入 `MODE_BLINK` 后，LED 以 500 ms 亮 / 500 ms 灭的节奏闪烁，周期约一秒；
4. **按住 BOOT 不放**，模式只切换一次，不会连跳；
5. 上电时按住 BOOT 再复位，程序启动后不把这次按住当成新按下。

## 三个容易踩的点

- **`key_poll()` 里不许有 `vTaskDelay()`。** 消抖靠时间戳比较，一延时就会把主循环的 10 ms 节拍一起拖乱，闪烁会变粗糙。
- **闪烁相位用除法算，不用累加。** `elapsed / 500000` 的奇偶决定了亮灭；写成“点亮、等 500 ms、熄灭”就会在等待期间停止扫键，按键会失灵或迟钝。
- **`s_press_allowed` 是“长按只算一次”的关键。** 少了它，按住期间每轮稳定判断都会再报一次事件，模式会连跳。

> 教学版沿用文章写法，省略了 `gpio_config()` 的返回值检查。生产代码应判断 `esp_err_t`，让初始化失败立刻暴露。
