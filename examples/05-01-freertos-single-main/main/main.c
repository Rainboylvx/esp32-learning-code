/*
 * 第 05 课的单文件版本：任务、队列与任务通知。
 *
 * 与 BSP 分层版（../05-freertos-task-queue-notify/）逻辑完全相同，
 * 区别只在于实现位置：分层版把 KEY、LED 放在 components/BSP/ 下，
 * 这里为了「一屏读完」，把 GPIO 细节、三个任务和 app_main 都写进 main.c。
 *
 * 阅读顺序：① 配置 → ② 按键 → ③ LED → ④ 通信对象 → ⑤ 三个任务 → ⑥ 入口
 */
#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "freertos_demo";

/* ==================== ① 硬件与参数配置 ==================== */

#define BOOT_KEY_GPIO GPIO_NUM_0      /* DNESP32S3 V1.2：BOOT 按键按下接地 */
#define BOOT_KEY_ACTIVE_LEVEL 0       /* 按下 = 低电平 */
#define BOOT_KEY_RELEASED_LEVEL 1     /* 松开 = 高电平 */
#define KEY_DEBOUNCE_MS 10            /* 机械按键抖动一般在这个量级内结束 */

#define LED_GPIO GPIO_NUM_1           /* 板载红色 LED，低电平点亮 */

#define KEY_SCAN_INTERVAL_MS 10       /* 按键任务两次扫描之间的间隔 */
#define EVENT_QUEUE_LENGTH 8          /* 队列最多暂存 8 条未处理事件 */
#define TASK_STACK_SIZE 3072          /* ESP-IDF 中 xTaskCreate() 的单位是字节 */
#define TASK_PRIORITY 5

/* 教学用的「合批窗口」：收到第一次通知后再等这段时间，
   把陆续到达的通知一起取走，返回值才会大于 1。
   真实产品里这种窗口常用于合并高频事件，避免每个事件都刷一次日志。 */
#define STATUS_BATCH_WINDOW_MS 300

/* ==================== ② 按键（原 BSP/KEY/key.c） ==================== */

typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_BOOT_PRESS, /* BOOT 完成了一次有效按下 */
} key_event_t;

/* true 表示已经确认按键处于松开状态，可以接收下一次按下。 */
static bool s_key_ready = true;

static void key_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        /* 原理图未画外部上拉；内部上拉让松开时的 GPIO0 稳定为高电平。 */
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        /* 本课使用轮询，中断留到 GPIO 外部中断实验。 */
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);

    s_key_ready = true;
}

static key_event_t key_scan(void)
{
    const int level = gpio_get_level(BOOT_KEY_GPIO);

    if (s_key_ready && level == BOOT_KEY_ACTIVE_LEVEL) {
        /* 首次读到低电平后等触点稳定，再确认一次才认这次按下。 */
        vTaskDelay(pdMS_TO_TICKS(KEY_DEBOUNCE_MS));

        if (gpio_get_level(BOOT_KEY_GPIO) == BOOT_KEY_ACTIVE_LEVEL) {
            s_key_ready = false; /* 锁住本次按下，持续按住不再重复产生事件 */
            return KEY_EVENT_BOOT_PRESS;
        }
    } else if (!s_key_ready && level == BOOT_KEY_RELEASED_LEVEL) {
        /* 松开同样会抖动，确认稳定为高电平后才允许下一次按下。 */
        vTaskDelay(pdMS_TO_TICKS(KEY_DEBOUNCE_MS));

        if (gpio_get_level(BOOT_KEY_GPIO) == BOOT_KEY_RELEASED_LEVEL) {
            s_key_ready = true;
        }
    }

    return KEY_EVENT_NONE;
}

/* ==================== ③ LED（原 BSP/LED/led.c） ==================== */

static void led_set(bool on)
{
    /* 业务语义 true = 亮；硬件是低电平点亮，故取反。 */
    gpio_set_level(LED_GPIO, on ? 0 : 1);
}

static void led_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        /* 板上已有完整的 LED 外部电路，不启用内部上下电阻。 */
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);
    led_set(false);
}

/* ==================== ④ 通信对象 ==================== */

/* 应用层事件。它与 key_event_t 是两个概念：key_event_t 描述「GPIO0 发生了什么」，
   app_event_type_t 描述「应用接下来要做什么」。多一层翻译，任务才不依赖按键实现。 */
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

/* ==================== ⑤ 三个任务 ==================== */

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

/* 统计：接收轻量通知并累计已处理事件数。 */
static void status_task(void *arg)
{
    (void)arg;
    uint32_t total_events = 0;

    while (1) {
        /* 先等第一次通知，读取后清零。 */
        uint32_t received = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        /* 合批窗口：故意再等 300ms，让这段时间内到达的通知先积压。 */
        vTaskDelay(pdMS_TO_TICKS(STATUS_BATCH_WINDOW_MS));

        /* 第二个参数为 0：不等待，把窗口内余下的通知一次取走。 */
        received += ulTaskNotifyTake(pdTRUE, 0);

        total_events += received;

        ESP_LOGI(TAG,
                 "notification: received=%lu, total=%lu",
                 (unsigned long)received,
                 (unsigned long)total_events);
    }
}

/* ==================== ⑥ 入口 ==================== */

void app_main(void)
{
    /* 1. 先初始化硬件与队列，确保任务启动前通信通道已就绪。 */
    led_init();
    key_init();
    s_event_queue = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(app_event_t));

    /* 2. 数据流：key_task → 队列 → led_task → 通知 → status_task。
          创建顺序却相反：先建被通知方并拿到句柄，led_task 才能向它发通知。 */
    xTaskCreate(status_task, "status_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY,
                &s_status_task_handle);
    xTaskCreate(led_task, "led_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
    xTaskCreate(key_task, "key_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);

    ESP_LOGI(TAG, "Ready: press BOOT to send an event");

    /* app_main 也是任务，返回后由 IDF 删除；上面三个任务继续跑。 */
}
