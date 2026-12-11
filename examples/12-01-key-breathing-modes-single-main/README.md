# 12-01 按键切换呼吸灯模式（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 12 课（阶段项目）的**单文件实现**：BOOT 每按一次，LED 模式前进一格——**熄灭 → 常亮 → 呼吸 → 熄灭**；按住只算一次。

全部代码在 `main/main.c`，按六段组织：

| 段 | 内容 | 分层版中的位置 |
| --- | --- | --- |
| ① | 硬件与参数（`LEDC_FREQ_HZ`、`KEY_POLL_MS`、`REFRESH_MS`、`BREATH_PERIOD_US`） | `PWM_LED/pwm_led.h` + `KEY/key.c` 顶部 |
| ② | PWM 输出（`pwm_led_init()`、`pwm_led_set()`） | `components/BSP/PWM_LED/pwm_led.c` |
| ③ | 状态机（`app_mode_t`、`app_model_next()`、`app_model_brightness()`） | `main/app_model.c` |
| ④ | 事件（`event_t`、`s_events`、`tick_callback()`、`key_task()`） | `main/main.c` |
| ⑤ | 按键消抖（`key_init()`、`key_poll()`） | `components/BSP/KEY/key.c` |
| ⑥ | 入口 `app_main()`：建队列、起生产者、消费循环 | `main/main.c` |

## 两个生产者，一个消费者

```text
按键任务（10 ms 扫描）    ──xQueueSend(..., portMAX_DELAY)──┐   模式切换不能丢
                                                          ├──► 事件队列(16) ──► 主任务
esp_timer 回调（20 ms）   ──xQueueSend(..., 0)─────────────┘   刷新可以丢
                                                                    │
                         app_model_next() / app_model_brightness() ──┤
                                          pwm_led_set()（变了才写） ◄─┘
```

只有主任务改 `model` 和 PWM，所以一把锁都不需要。

## 与分层版的差异

- 纯逻辑 `app_model_*` 从 `main/app_model.c` 内联成 `static` 函数；
- 分层版的 `tests/model_test.c`（主机侧单元测试）**不在本工程**：`static` 函数无法从外部链接。要跑那份测试请用 [分层版](../12-key-breathing-modes/)；
- 逻辑与行为完全一致。

```bash
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"
idf.py set-target esp32s3   # 首次构建才需要
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

## 实测

`idf.py build` 零警告，镜像 `0x32280` 字节，分区剩 80%。烧录后上电灯灭（`APP_OFF`），按一次 BOOT：

```text
I (253) main_task: Calling app_main()
I (59477) modes: mode=1 (0=OFF, 1=ON, 2=BREATH)
```

再按两次依次进入 `mode=2`（呼吸）与 `mode=0`（熄灭）。

## 三个容易踩的点

- **先建队列，再启动生产者。** 反过来的话 `key_task` 可能往还没创建的队列里写。
- **`EVENT_TICK` 用 `0`、`EVENT_KEY` 用 `portMAX_DELAY`。** 亮度按绝对时间现算，丢一拍会自愈；模式切换丢了就是按键失灵。
- **按键和亮度计算必须分开。** 如果把亮度计算塞进 `if (event == EVENT_KEY)` 里，呼吸模式在没有按键时就再也不会刷新。
