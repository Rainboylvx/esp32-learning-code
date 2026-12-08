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

/* 教学用的「合批窗口」：收到第一次通知后再等这段时间，
   把陆续到达的通知一起取走，返回值才会大于 1。
   真实产品里这种窗口常用于合并高频事件，避免每个事件都刷一次日志。 */
#define STATUS_BATCH_WINDOW_MS 300

static const char *TAG = "freertos_demo";

/* 应用层事件。它与 BSP 的 key_event_t 是两个概念：key_event_t 描述「GPIO0 发生了什么」，
   app_event_type_t 描述「应用接下来要做什么」。多一层翻译，main 才不依赖按键的实现细节。 */
typedef enum {
    APP_EVENT_BOOT_PRESSED = 1,
} app_event_type_t;

/* 队列按值拷贝整个结构体，生产者可以直接用栈上的局部变量投递。
   目前只有一个事件类型也要用结构体：以后加字段时不必改函数签名。 */
typedef struct {
    app_event_type_t type;
    TickType_t tick; /* 事件产生时的 tick；打印时要乘 portTICK_PERIOD_MS 换成毫秒 */
} app_event_t;

/* 句柄只在 app_main 创建任务前写入，运行期只读——
   它们不是「可变的共享状态」，所以不需要互斥锁。 */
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

        /* 让出 CPU 给其他任务。注意这 10ms 只是扫描间隔：
           若 key_scan() 正在做消抖，它内部还会各延时 10ms，一次按下确认约需 20~30ms。 */
        vTaskDelay(pdMS_TO_TICKS(KEY_SCAN_INTERVAL_MS));
    }
}

/* 消费者：独占 LED 状态，按队列顺序处理事件。 */
static void led_task(void *arg)
{
    (void)arg;
    bool led_on = false;
    app_event_t event;

    while (1) {
        /* 队列为空时本任务挂起，不占 CPU。
           portMAX_DELAY 表示无限等待，因此这里不会超时返回，不必再查返回值。 */
        xQueueReceive(s_event_queue, &event, portMAX_DELAY);

        if (event.type == APP_EVENT_BOOT_PRESSED) {
            led_on = !led_on;
            led_set(led_on);
            /* tick × portTICK_PERIOD_MS 换成毫秒：HZ=100 时 1 tick = 10ms，
               直接打印 tick 读者无法和真实时间对上。 */
            ESP_LOGI(TAG,
                     "queue event: t=%lums, LED %s",
                     (unsigned long)(event.tick * portTICK_PERIOD_MS),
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
        /* 先等第一次通知，再留一个 300ms 的合批窗口。
           这期间到达的通知会一起被取走，返回值就可能大于 1。 */
        uint32_t received = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(STATUS_BATCH_WINDOW_MS));
        received += ulTaskNotifyTake(pdTRUE, 0); /* 不等待，把窗口内余下的都取走 */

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

    /* 数据流：key_task → 队列 → led_task → 通知 → status_task。
       创建顺序却相反：先建被通知方并拿到句柄，led_task 才能向它发通知。 */
    xTaskCreate(status_task, "status_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY,
                &s_status_task_handle);
    xTaskCreate(led_task, "led_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
    xTaskCreate(key_task, "key_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);

    ESP_LOGI(TAG, "Ready: press BOOT to send an event");

    /* app_main 也是任务，返回后由 IDF 删除；上面三个任务继续跑。 */
}
