# 08-01 任务看门狗（单文件版）

本工程用于正点原子 DNESP32S3 V1.2，是第 08 课的**单文件实现**：用任务看门狗（TWDT）同时监测两个订阅者——固定在 CPU0 的工作任务 `wdt_worker`，以及同核的空闲任务 `IDLE0`。

与 [08-task-watchdog](../08-task-watchdog/) 的唯一区别是**故障开关的位置**：那边用 `main/Kconfig.projbuild` 定义 `CONFIG_DEMO_WDT_FAULT`，需要两套 sdkconfig 分别构建；这里改成 `main/main.c` 顶部的宏，改一行就能切换，不需要 menuconfig。

```c
/* main/main.c 顶部 */
#define WDT_FAULT_DEMO 0   /* 1 = 故障版，0 = 正常版 */
```

全部代码在 `main/main.c`，按三段组织：

| 段 | 内容 |
| --- | --- |
| ① | 开关与参数（`WDT_FAULT_DEMO`、`WDT_TIMEOUT_MS`、`WDT_IDLE_CORE_MASK`、栈与优先级） |
| ② | `worker()`：`esp_task_wdt_add(NULL)` 报名 → 每轮 `reset()` 报到 → `vTaskDelay()` 让出 CPU |
| ③ | `app_main()`：`esp_task_wdt_init()` 配置 3 s 超时 + CPU0 空闲任务 → 创建固定到 CPU0 的 worker |

## 编译与烧录

```bash
# 每个新终端先激活 ESP-IDF。
source "$HOME/.espressif/tools/activate_idf_v5.5.4.sh"

# 在本工程根目录首次设置目标并编译。
idf.py set-target esp32s3
idf.py build

# 将端口替换为实际串口。
idf.py -p /dev/ttyACM0 flash monitor
```

本课无需额外接线，全部现象通过串口观察。

## 第一轮：正常版（`WDT_FAULT_DEMO 0`）

预期串口持续输出：

```text
I (...) wdt_demo: healthy batch 1
I (...) wdt_demo: healthy batch 2
I (...) wdt_demo: healthy batch 3
```

至少观察 30 秒，确认 `healthy batch` 一直递增，没有 `task_wdt` 超时日志。

## 第二轮：故障版（`WDT_FAULT_DEMO 1`）

把宏改成 `1` 重新 `idf.py build flash monitor`。预期先打印三条 `healthy batch`，之后出现：

```text
W (...) wdt_demo: FAULT: busy loop on CPU0, no yield / feed
E (...) task_wdt: Task watchdog got triggered.
E (...) task_wdt: The following tasks/users did not reset the watchdog in time:
E (...) task_wdt:  - IDLE0 (CPU 0)
E (...) task_wdt:  - wdt_worker (CPU 0)
```

两个名字同时出现，是本课的核心现象：

- `wdt_worker` 在 6 秒忙等里一次 `esp_task_wdt_reset()` 都没调 → 自己漏报；
- 它优先级 5 高于空闲任务的 0，又一直就绪 → `IDLE0` 拿不到 CPU，也就无法通过空闲钩子报到。

因为 `trigger_panic = true`，超时后固件会 panic 并重启，可能反复进入故障版。取到完整日志后按 `Ctrl+]` 退出 monitor，把宏改回 `0` 再烧回正常版。

## 修复思路

真实业务里不要长时间霸占 CPU：把长操作拆成有限批次，每批结束后 `esp_task_wdt_reset()` 报到，再用 `vTaskDelay()`、等队列或等信号量真正阻塞，给同核空闲任务留出运行机会。只调 `taskYIELD()` 不够——worker 仍然就绪且优先级最高，调度器重新选择还是它。

## 实板记录

- 目标板：正点原子 DNESP32S3（ESP32-S3-WROOM-1-N16R8），工具链 ESP-IDF v5.5.4，端口 `/dev/ttyACM0`。
- 正常版与故障版的串口现象待实板验收；`sdkconfig.defaults` 中的 `CONFIG_ESP_TASK_WDT_INIT=n` 是必需的，否则 IDF 会先自动初始化 TWDT，与 `app_main` 里的显式配置冲突。

> 教学版省略了 `esp_task_wdt_init()`、`esp_task_wdt_add()`、`xTaskCreatePinnedToCore()` 的返回值检查。生产代码应逐项判断，让初始化失败立刻暴露。
