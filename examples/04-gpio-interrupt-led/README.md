# 04 GPIO 外部中断控制 LED

正点原子 DNESP32S3 V1.2：BOOT 按键接 GPIO0（下降沿），板载红色用户 LED 接 GPIO1（低电平点亮）。

按下 BOOT 一次，LED 翻转一次，串口打印 `BOOT press, LED on` / `BOOT press, LED off`（TAG 为 `gpio_interrupt_demo`）。长按不会连续翻转。

```bash
# 每个新终端先激活 ESP-IDF。
source "$HOME/.espressif/tools/activate_idf_v5.5.5.sh"

# 首次设置目标并编译。
idf.py set-target esp32s3
idf.py build

# 端口换成插上开发板后实际出现的串口。
idf.py -p '/dev/cu.替换为开发板端口' flash monitor
```

按 `Ctrl+]` 退出串口监视器。GPIO0 同时是启动配置引脚，上电或复位时一直按住 BOOT 可能进入下载模式。

## 代码结构

```text
main/main.c          业务：收到一次按键就翻转 LED 并打日志
components/BSP/LED/  板载 LED：引脚与电平极性
components/BSP/KEY/  BOOT 键：下降沿中断 -> 内部队列 -> key_wait_press()
```

中断服务程序只把引脚号丢进队列就返回，消抖与「等松手」都由 `key_wait_press()` 在任务上下文完成。

> 教学版省略了返回值检查。生产代码应在 `key_init()`、`led_init()`、`xTaskCreate()` 等调用外加上 `ESP_ERROR_CHECK()`，让初始化失败立刻暴露而不是带着半初始化状态继续跑。
