# 11-01 面包板上的呼吸灯（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 11 课的**番外**：第一次把 LED 接到面包板上，用**一个 GPIO** 让它自己呼吸。全部逻辑在一个 `main/main.c` 里，不用 BSP、不用按键、不用硬件渐变单元。

## 接线

```text
DNESP32S3 右下角 2×9 座子
  丝印 3V3 ──> 面包板正极轨
  丝印 GND ──> 面包板负极轨
  丝印 D0  ──> 330Ω ──> LED 长脚(阳极)
                        LED 短脚(阴极) ──> 负极轨
```

| 座子丝印 | 网络 | 接到哪里 |
| --- | --- | --- |
| `3V3` | VCC3.3 | 面包板正极轨 |
| `GND` | GND | 面包板负极轨 |
| `D0` | `OV_D0` = **GPIO4** | 330Ω 电阻 → LED 长脚 |

- 只用 3.3V，**不要**接同一排的 `5V`。
- 这颗外接 LED 是**高电平点亮**，与板载 GPIO1 红色 LED 的低电平点亮相反。
- 电阻 220Ω～1kΩ 都能用；330Ω 时电流约 `(3.3 − 1.9) / 330 ≈ 4.2 mA`。

## 代码结构

| 段 | 内容 |
| --- | --- |
| ① | 硬件与参数（`LED_GPIO`、`LEDC_FREQ_HZ`、`LEDC_DUTY_MAX`、`DUTY_STEP`、`STEP_DELAY_MS`） |
| ② | `led_set_duty()`：`ledc_set_duty()` + `ledc_update_duty()` |
| ③ | `led_init()`：LEDC 三步（定时器 → 通道 → 占空比） |
| ④ | `breathe_once()`：0→1023 渐亮，1023→0 渐暗，每步 5 ms |
| ⑤ | `app_main()`：初始化后反复 `breathe_once()` |

```bash
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"
idf.py set-target esp32s3   # 首次构建才需要
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

## 实测

`idf.py build` 零警告，`11-01-breadboard-breathing-single-main.bin` 为 `0x30560`，分区剩 81%。烧录后串口每半程输出一条耗时：

```text
I (251) main_task: Calling app_main()
I (1535) breathe: fade up: 1280 ms
I (2815) breathe: fade down: 1279 ms
I (4095) breathe: fade up: 1279 ms
```

每个半程稳定在 1279～1280 ms，一次完整呼吸约 2.56 s。

## 调参

| 想改什么 | 改哪里 | 效果 |
| --- | --- | --- |
| 呼吸更快 | 调小 `STEP_DELAY_MS` 或调大 `DUTY_STEP` | 半程时间 ≈ (1024 / `DUTY_STEP`) × `STEP_DELAY_MS` |
| 更平滑 | 调小 `DUTY_STEP` 或提高分辨率（`LEDC_TIMER_10_BIT` 已是 1024 级） | 台阶更小，但同样半程时间要更多步 |
| 更亮 | 把电阻换小 | 电流变大，注意别超过单脚 40 mA |
| 改成半亮常开验证接线 | 把 `while (1)` 里换成 `led_set_duty(512);` | LED 恒定半亮，便于判断接错 |
