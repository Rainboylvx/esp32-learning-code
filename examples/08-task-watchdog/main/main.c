/*
 * 08-task-watchdog —— 任务看门狗（TWDT）与同核空闲任务监测
 *
 * 本课关掉 sdkconfig.defaults 里的自动初始化，在 app_main 里显式配置 TWDT，
 * 让「为什么超时 / 怎么修」看得清楚。
 */
#include "sdkconfig.h"

#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static void worker(void *arg)
{
    (void)arg;
    esp_task_wdt_add(NULL); /* NULL = 订阅当前任务；喂狗也必须由它自己完成 */
    unsigned rounds = 0;
    while (1) {
#if CONFIG_DEMO_WDT_FAULT
        if (rounds == 3) {
            ESP_LOGW("wdt_demo", "FAULT: busy loop on CPU0, no yield / feed");
            int64_t deadline = esp_timer_get_time() + 6000000;
            /* 故障注入：中断仍可执行，但同核低优先级 IDLE0 无法运行。 */
            while (esp_timer_get_time() < deadline) { }
        }
#endif
        esp_task_wdt_reset(); //?? 重置
        ESP_LOGI("wdt_demo", "healthy batch %u", ++rounds);
        /* 修复版：把长业务拆成有限批次，并在批次之间阻塞让出 CPU。 */
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void app_main(void)
{
    // ?? 初始化: 初始化任务看门狗
    esp_task_wdt_init(&(esp_task_wdt_config_t){
        .timeout_ms = 3000,
        .idle_core_mask = 1U << 0, /* 同时监测 CPU0 空闲任务能否获得运行机会 */
        .trigger_panic = true,
    });

    //??  xTaskCreatePinnedToCore
    // 将 worker 固定在 CPU0	
    xTaskCreatePinnedToCore(worker, "wdt_worker", 3072, NULL, 5, NULL, 0);
}
