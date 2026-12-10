/*
 * 第 08 课的单文件版本：任务看门狗（TWDT）与同核空闲任务监测。
 *
 * 故障版 / 正常版只由文件顶部的 WDT_FAULT_DEMO 宏切换，不依赖 menuconfig：
 *   0 → 正常版：worker 每 100 ms 报一次到并阻塞让出 CPU
 *   1 → 故障版：第 4 轮进入 6 秒忙等，既不报到也不让出 CPU
 *
 * sdkconfig.defaults 关掉了 TWDT 的自动初始化（CONFIG_ESP_TASK_WDT_INIT=n），
 * 由 app_main 显式配置，让「谁被监测、为什么超时、怎么修」看得清楚。
 *
 * 阅读顺序：① 开关与参数 → ② worker 任务 → ③ 入口
 */
#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "wdt_demo";

/* ==================== ① 开关与参数 ==================== */

/* 1 = 故障版（忙等 6 秒），0 = 正常版。改这一行即可切换，无需 menuconfig。 */
#define WDT_FAULT_DEMO 0

/* 所有订阅者共享的超时阈值：3 秒内每人都必须报一次到。 */
#define WDT_TIMEOUT_MS 3000
/* 只监测 CPU0 的空闲任务：bit0 = CPU0（两个核都监测可写 0b11）。 */
#define WDT_IDLE_CORE_MASK (1U << 0)

/* 故障分支的忙等时长：6 秒，明显超过 3 秒超时阈值。 */
#define FAULT_BUSY_US 6000000
/* 健康批次之间的阻塞时长，也是 worker 的报告周期。 */
#define HEALTHY_DELAY_MS 100

#define TASK_STACK_SIZE 3072 /* ESP-IDF 中 xTaskCreate() 的单位是字节 */
#define TASK_PRIORITY 5      /* 高于空闲任务的 0，所以忙等时 IDLE0 抢不到 CPU */

/* ==================== ② worker 任务 ==================== */

static void worker(void *arg)
{
    (void)arg;

    /* 报名：NULL = 订阅当前正在运行的这个任务。
       从这一刻起，本任务必须定期调用 esp_task_wdt_reset()。 */
    esp_task_wdt_add(NULL);

    unsigned rounds = 0;
    while (1) {
#if WDT_FAULT_DEMO
        /* 故障注入：第 4 轮开始忙等 6 秒，中间既不 reset 也不阻塞。 */
        if (rounds == 3) {
            ESP_LOGW(TAG, "FAULT: busy loop on CPU0, no yield / feed");
            int64_t deadline = esp_timer_get_time() + FAULT_BUSY_US;
            /* 忙等期间中断仍可执行，但同核低优先级的 IDLE0 拿不到运行机会。 */
            while (esp_timer_get_time() < deadline) { }
        }
#endif

        /* 报到：报告本轮工作完成。reset 代表「当前正在运行的任务」上报。 */
        esp_task_wdt_reset();

        ESP_LOGI(TAG, "healthy batch %u", ++rounds);

        /* 阻塞 100 ms：worker 离开就绪队列，调度器才有机会选中 IDLE0，
           空闲任务被选中时 IDF 内部替它报到。只调 taskYIELD() 不够。 */
        vTaskDelay(pdMS_TO_TICKS(HEALTHY_DELAY_MS));
    }
}

/* ==================== ③ 入口 ==================== */

void app_main(void)
{
    /* 配置 TWDT：3 s 共享超时，同时监测 CPU0 空闲任务，超时直接 panic。 */
    esp_task_wdt_init(&(esp_task_wdt_config_t){
        .timeout_ms = WDT_TIMEOUT_MS,
        .idle_core_mask = WDT_IDLE_CORE_MASK,
        .trigger_panic = true,
    });

    /* 创建 worker 并固定在 CPU0：栈 3072 字节、优先级 5。
       两个 NULL 分别表示不传业务参数、不接收任务句柄。 */
    xTaskCreatePinnedToCore(worker, "wdt_worker", TASK_STACK_SIZE, NULL,
                           TASK_PRIORITY, NULL, 0);

    /* 切到故障版时，这里会先打印三条 healthy batch，随后 TWDT 超时并列出
       IDLE0 与 wdt_worker 两个未按时报到的订阅者。 */
}
