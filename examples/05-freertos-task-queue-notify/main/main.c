#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "key.h"
#include "led.h"

// 队列最多暂存 8 个尚未处理的按键事件。人的按键速度很慢，
// 这里留多个位置是为了让读者看清「队列可以排队」的含义。
#define EVENT_QUEUE_LENGTH 8

#define TASK_STACK_SIZE 3072 /* IDF 中 xTaskCreate() 的栈单位是字节 */
#define TASK_PRIORITY 5
#define KEY_SCAN_INTERVAL_MS 10

static const char *TAG = "freertos_demo";

/* 应用层目前只有一种事件，之后可以继续增加其他输入。 */
typedef enum {
    APP_EVENT_BOOT_PRESSED = 1,
} app_event_type_t;

/* 队列按值拷贝整个结构体，生产者可以直接用栈上的局部变量投递。 */
typedef struct {
    app_event_type_t type;
    TickType_t tick; /* 事件产生时的 tick，便于观察时序 */
} app_event_t;

static QueueHandle_t s_event_queue;
static TaskHandle_t s_status_task_handle;

/* 生产者：把物理按键动作转换成应用事件。 */
static void key_task(void *arg)
{
    (void)arg;

    while (1) {
        if (key_scan() == KEY_EVENT_BOOT_PRESS) {
            const app_event_t event = {
                .type = APP_EVENT_BOOT_PRESSED,
                .tick = xTaskGetTickCount(),
            };
            /* portMAX_DELAY：队列满时阻塞等待，不忙等，也不悄悄丢事件。 */
            xQueueSend(s_event_queue, &event, portMAX_DELAY);
        }

        vTaskDelay(pdMS_TO_TICKS(KEY_SCAN_INTERVAL_MS)); /* 让出 CPU 给其他任务 */
    }
}

/* 消费者：独占 LED 状态，按队列顺序处理事件。 */
static void led_task(void *arg)
{
    (void)arg;
    bool led_on = false;
    app_event_t event;

    while (1) {
        /* 队列为空时本任务挂起，不占 CPU。 */
        if (xQueueReceive(s_event_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        if (event.type == APP_EVENT_BOOT_PRESSED) {
            led_on = !led_on;
            led_set(led_on);
            ESP_LOGI(TAG,
                     "queue event: tick=%lu, LED %s",
                     (unsigned long)event.tick,
                     led_on ? "on" : "off");

            /* 通知只表达「又处理完一个事件」，不必再建第二个队列。 */
            xTaskNotifyGive(s_status_task_handle);
        }
    }
}

/* 状态：接收轻量通知并累计已处理事件数。 */
static void status_task(void *arg)
{
    (void)arg;
    uint32_t total_events = 0;

    while (1) {
        /* pdTRUE 表示读取后清零；唤醒前若累计了多次通知，返回值会大于 1。 */
        const uint32_t received = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        total_events += received;

        ESP_LOGI(TAG,
                 "notification: received=%lu, total=%lu",
                 (unsigned long)received,
                 (unsigned long)total_events);
    }
}

void app_main(void)
{
    led_init();
    key_init();

    s_event_queue = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(app_event_t));

    /* 先创建 status_task 并拿到句柄，led_task 才能向它发通知。 */
    xTaskCreate(status_task, "status_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY,
                &s_status_task_handle);
    xTaskCreate(led_task, "led_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
    xTaskCreate(key_task, "key_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);

    ESP_LOGI(TAG, "Ready: press BOOT to send an event");

    /* app_main 也是任务，返回后由 IDF 删除；上面三个任务继续跑。 */
}
