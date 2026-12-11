# 11-02 LEDC 硬件渐变呼吸灯（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 11 课的**单文件实现**：LEDC 产生 5 kHz PWM，硬件渐变单元自动把占空比从 0 推到 1023、再推回 0；BOOT 键可以暂停，再按一次从暗端重新开始。

全部代码在 `main/main.c`，按五段组织：

| 段 | 内容 | 分层版中的位置 |
| --- | --- | --- |
| ① | 硬件与参数（`LED_GPIO`、`LEDC_FREQ_HZ`、`FADE_MS`、`POLL_MS`、`DEBOUNCE_US`） | `components/BSP/PWM_LED/pwm_led.h` + `KEY/key.c` 顶部 |
| ② | PWM 输出（`pwm_led_init()`、`pwm_led_set()`，含 `output_invert`） | `components/BSP/PWM_LED/pwm_led.c` |
| ③ | 硬件渐变（`fade_init()`、`fade_to()`、`fade_stop()`） | `components/BSP/PWM_LED/fade.c` |
| ④ | 完成回调 `fade_done()`，运行在 ISR，只发任务通知 | `components/BSP/PWM_LED/fade.c` |
| ⑤ | 入口 `app_main()`：按键优先于本轮的完成通知 | `main/main.c` |

任务与硬件的分工：

```text
任务  fade_to(x, ms)  ──►  LEDC 硬件逐级改占空比（5 kHz 载波，任务不参与）
                              │
      fade_done()（ISR）◄───── 走到目标
            │ vTaskNotifyGiveFromISR()
            ▼
任务  ulTaskNotifyTake(pdTRUE, 0)  ──► 反向发起下一段
```

与 [BSP 分层版](../11-ledc-hardware-fade/) 逻辑完全相同，区别只是把 `KEY`、`PWM_LED` 两个模块内联进了 `main.c`。

```bash
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"
idf.py set-target esp32s3   # 首次构建才需要
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

## 实测

`idf.py build` 零警告，镜像 `0x32d00` 字节，分区剩 80%。串口每完成一段打印一行下一段目标：

```text
I (253) main_task: Calling app_main()
I (1077) fade: next segment -> 0
I (1897) fade: next segment -> 1023
I (2717) fade: next segment -> 0
```

相邻两行相差约 **820 ms**。

## 为什么是 820 ms 而不是 1000 ms

`ledc_set_fade_with_time(..., 1000)` 只是请求值。LEDC 硬件按“每 N 个 PWM 周期升一级 duty”实现渐变，N 只能取整：

```text
每个 PWM 周期能升的级数 = 1023 级 / (5 kHz × 1 s) = 0.2046 级/周期
取整后每 N=4 个周期升 1 级 -> 1023 × 4 / 5000 = 818 ms
```

所以实际时长由“分辨率 × 频率 × 请求时长”的整除关系决定，换频率或换分辨率都会变。想要精确时长，应实测反推，不要假设请求值等于实际值。

## 验收清单

1. LED 连续渐亮渐暗，看不到闪烁；
2. 任意中间亮度按 BOOT，亮度立刻停住，串口打印 `paused`；
3. 再按一次，亮度先跳到最暗再重新渐亮，串口打印 `restart from dark`；
4. 按住 BOOT 不放只切换一次；
5. 渐变期间按键响应及时（渐变是硬件在跑，任务每 10 ms 都能扫键）。
