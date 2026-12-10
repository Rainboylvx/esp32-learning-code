# 10-01 软件 PWM（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 10 课的**单文件实现**：用 GPTimer 报警中断在 GPIO1 上软件合成 **100 Hz** PWM，任务每隔约 1.5 秒改一次亮度，LED 按 **全灭 → 25% → 50% → 75% → 全亮** 循环。

全部代码在 `main/main.c`，按五段组织：

| 段 | 内容 | BSP 分层版中的位置 |
| --- | --- | --- |
| ① | 硬件与参数（`PWM_GPIO`、`SOFT_PWM_SLOTS`、`SLOT_US`、`GPTIMER_RESOLUTION_HZ`） | `components/BSP/SOFT_PWM/soft_pwm.h` + `soft_pwm.c` 顶部 |
| ② | **槽状态机** `on_slot()`：周期边界换亮度 → 按槽号比较输出 → 槽号回绕 | `components/BSP/SOFT_PWM/soft_pwm.c`（ISR） |
| ③ | `soft_pwm_set()`：临界区内写 `s_pending`，越界忽略 | 同上（任务上下文） |
| ④ | `soft_pwm_init()`：GPIO → `gptimer_new_timer` → 注册回调 → 设报警 → enable/start | 同上 |
| ⑤ | `app_main()`：循环提交五个档位，`vTaskDelay()` 停顿 | `main/main.c` |

两个变量的分工是这一课的核心：

```text
任务：soft_pwm_set(x)  ──临界区──>  s_pending = x   （随时可改）
                                        │
ISR：s_phase == 0 时抄一次  ────────────┘
                                        ↓
                                   s_active = s_pending   （本周期生效）
                                        │
ISR：每个槽比较 s_phase < s_active  ──> GPIO1 写 0（亮）或 1（灭）
```

`s_pending` 和 `s_active` 分开，是为了让**新亮度只在周期边界生效**。如果 ISR 直接读 `s_pending`，一次改动可能落在周期中途，当拍就会出现半新半旧的畸形脉冲。

与 [BSP 分层版](../10-software-pwm/) 逻辑完全相同，区别只是把 `SOFT_PWM` 模块内联进了 `main.c`。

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

1. 上电先熄灭，随后每约 1.5 秒换一档，亮度按 0% → 25% → 50% → 75% → 100% 变化；
2. 串口每 1.5 秒输出一条 `soft_pwm: logical brightness=…%`；
3. 100% 档最亮、0% 档全灭；中间三档能明显看出亮度差；
4. 盯着 LED **快速晃动视线**（或用手机慢动作拍摄），应能看到 100 Hz 的亮灭条纹——这是波形在“软件合成”的直接证据。

## 三个容易踩的点

- **任务睡多久和 PWM 周期无关。** `vTaskDelay(1500)` 只控制演示档位的停留时间；真正的 500 µs 节拍来自 GPTimer 报警，任务睡着时波形不停。
- **`volatile` 不能替代临界区。** ESP32-S3 是双核，任务和 ISR 可能同时访问 `s_pending`，必须用 `portENTER_CRITICAL()` / `portENTER_CRITICAL_ISR()`。
- **亮度只在 `s_phase == 0` 时更新。** 在周期中途改 `s_active`，当拍就会出现占空比异常的脉冲，肉眼表现为闪一下。

> 教学版沿用文章写法，省略了 `gpio_config()`、`gptimer_*` 系列函数的返回值检查。生产代码应逐个判断 `esp_err_t`，让初始化失败立刻暴露。
