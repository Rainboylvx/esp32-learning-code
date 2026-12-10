#include "sdkconfig.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "exio.h"
#include "oled.h"

enum {
    STEP_HELLO = 1,
    STEP_FACE,
    STEP_SLIDESHOW,
    STEP_BUTTON,
    STEP_CLOCK,
    STEP_BALL,
    MOOD_COUNT = 3,
    BALL_SIZE = 5,
    HELLO_SCALE = 4,
    HELLO_PIXEL_HEIGHT = 7 * HELLO_SCALE,   // 5x7 字模放大 4 倍：宽 (5*6-1)*4=116，高 28
    BOOT_GPIO = GPIO_NUM_0,
    POLL_MS = 10,
    DEBOUNCE_US = 25000,
    SECOND_US = 1000000,
    BALL_INTERVAL_US = 200000,
    CLOCK_START_SECONDS = 8 * 3600,
    DAY_SECONDS = 24 * 3600,
};

static const char *TAG = "oled_demo";

typedef struct {
    int center_y;
    int radius;
} face_layout_t;

// 脸的大小要看同屏还有谁：R(U)N字占 y=48..55、6 小时钟占下 y=8..17、小球占 y=56..60。
static const face_layout_t s_face_layout[] = {
    [STEP_FACE] = {32, 28},      // 只有脸：56×56，几乎占满整屏
    [STEP_SLIDESHOW] = {32, 28}, // 同上
    [STEP_BUTTON] = {32, 28},    // 标签在左上角，跟脸不撞
    [STEP_CLOCK] = {40, 21},     // 时钟占 8..17 行，脸只能往下放（19..61）
    [STEP_BALL] = {36, 17},      // 还要给 56..60 行的小球留跑道
};

typedef struct {
    unsigned face;
    unsigned clock_seconds;
    int ball_x;
    int ball_dx;
    bool paused;
} demo_state_t;

typedef struct {
    bool raw_pressed;
    bool stable_pressed;
    int64_t changed_us;
} boot_button_t;

static esp_err_t display_init(void)
{
#ifndef CONFIG_LESSON_OLED_SIMPLE
    i2c_master_bus_handle_t onboard;
    ESP_RETURN_ON_ERROR(bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &onboard),
                        TAG, "onboard I2C bus");
    ESP_RETURN_ON_ERROR(exio_init(onboard), TAG, "XL9555 setup");
#endif

    i2c_master_bus_handle_t display;
    ESP_RETURN_ON_ERROR(bus_init(1, CONFIG_LESSON_OLED_SDA, CONFIG_LESSON_OLED_SCL, &display),
                        TAG, "display I2C bus");
    ESP_RETURN_ON_ERROR(oled_open(display), TAG, "add SSD1306");
    ESP_RETURN_ON_ERROR(oled_reset(), TAG, "initialize SSD1306 at 0x3c");
    return ESP_OK;
}

static esp_err_t boot_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    return gpio_config(&config);
}

static bool boot_pressed(boot_button_t *button, int64_t now_us)
{
    bool pressed = gpio_get_level(BOOT_GPIO) == 0;
    if (pressed != button->raw_pressed) {
        button->raw_pressed = pressed;
        button->changed_us = now_us;
    }

    if (pressed != button->stable_pressed && now_us - button->changed_us >= DEBOUNCE_US) {
        button->stable_pressed = pressed;
        return pressed;
    }
    return false;
}

static void draw_face(int center_x, int center_y, int radius, unsigned mood)
{
    // 轮廓用“实心圆挖空心”：画两圈细圆会因为半径差 1 而留下虚线状的缝。
    const int ring = radius >= 24 ? 3 : 2;
    oled_disc(center_x, center_y, radius, true);
    oled_disc(center_x, center_y, radius - ring, false);

    // 五官全取半径的分数，所以 r 从 17 到 28 都能自动排好，不用改一行。
    const int eye_dx = radius * 2 / 5;
    const int eye_dy = radius * 3 / 10;
    const int eye_radius = radius / 5 < 2 ? 2 : radius / 5;
    const int eye_y = center_y - eye_dy;

    if (mood == 1) {        // 眨眼：左眼闭上成一条线，右眼圆睁
        oled_hline(center_x - eye_dx - eye_radius, center_x - eye_dx + eye_radius, eye_y, true);
        oled_disc(center_x + eye_dx, eye_y, eye_radius, true);
    } else if (mood == 2) { // 笑眯眼：两只眼都变成 ^ 形弧
        oled_arc(center_x - eye_dx, eye_y + eye_radius, eye_radius + 2, 200, 340, true);
        oled_arc(center_x + eye_dx, eye_y + eye_radius, eye_radius + 2, 200, 340, true);
    } else {                // 睁眼
        oled_disc(center_x - eye_dx, eye_y, eye_radius, true);
        oled_disc(center_x + eye_dx, eye_y, eye_radius, true);
    }

    // 嘴：半径大一点、角度窄一点，才能得到宽而浅的弧度。
    const int mouth_radius = radius * 3 / 5;
    const int mouth_y = center_y + radius / 6;
    if (mood == 2) {        // 大笑：角度拉满，两圈像素当粗线
        oled_arc(center_x, mouth_y, mouth_radius, 15, 165, true);
        oled_arc(center_x, mouth_y, mouth_radius - 1, 15, 165, true);
    } else {
        oled_arc(center_x, mouth_y, mouth_radius, 30, 150, true);
        oled_arc(center_x, mouth_y, mouth_radius - 1, 30, 150, true);
    }
}

static void clock_text(char text[static 9], unsigned clock_seconds)
{
    unsigned hours = clock_seconds / 3600U % 24U;
    unsigned minutes = clock_seconds / 60U % 60U;
    unsigned seconds = clock_seconds % 60U;
    snprintf(text, 9, "%02u:%02u:%02u", hours, minutes, seconds);
}

static void draw_ball(int left)
{
    static const uint8_t rows[BALL_SIZE] = {0x0e, 0x1f, 0x1f, 0x1f, 0x0e};
    for (int row = 0; row < BALL_SIZE; ++row) {
        for (int column = 0; column < BALL_SIZE; ++column) {
            bool on = (rows[row] & (0x10U >> column)) != 0;
            oled_pixel(left + column, 56 + row, on);
        }
    }
}

static void move_ball(demo_state_t *demo)
{
    const int right_edge = OLED_WIDTH - BALL_SIZE;
    demo->ball_x += demo->ball_dx;
    if (demo->ball_x >= right_edge) {
        demo->ball_x = right_edge;
        demo->ball_dx = -demo->ball_dx;
    } else if (demo->ball_x <= 0) {
        demo->ball_x = 0;
        demo->ball_dx = -demo->ball_dx;
    }
}

static esp_err_t render_frame(int step, const demo_state_t *demo)
{
    oled_clear();
    if (step == STEP_HELLO) {
        oled_text5x7_center((OLED_HEIGHT - HELLO_PIXEL_HEIGHT) / 2, HELLO_SCALE, "HELLO");
        return oled_refresh();
    }

    const face_layout_t layout = s_face_layout[step];
    draw_face(OLED_WIDTH / 2, layout.center_y, layout.radius, demo->face);
    if (step >= STEP_BUTTON) {
        // 脸变大后底部全被占满，标签改放左上角（时钟从 8 行起，不撞）。
        oled_text(1, 0, demo->paused ? "PAUSED" : "RUNNING");
    }
    if (step >= STEP_CLOCK) {
        char text[9];
        clock_text(text, demo->clock_seconds);
        oled_text_scaled_center(8, 2, text);
    }
    if (step == STEP_BALL) {
        draw_ball(demo->ball_x);
    }
    return oled_refresh();
}

static void log_frame(int step, const demo_state_t *demo)
{
    if (step >= STEP_CLOCK) {
        char text[9];
        clock_text(text, demo->clock_seconds);
        ESP_LOGI(TAG, "step=%d clock=%s face=%u paused=%d ball_x=%d",
                 step, text, demo->face, demo->paused, demo->ball_x);
    } else {
        ESP_LOGI(TAG, "step=%d face=%u paused=%d", step, demo->face, demo->paused);
    }
}

static esp_err_t run_lesson(int step)
{
    if (step >= STEP_BUTTON) {
        ESP_RETURN_ON_ERROR(boot_init(), TAG, "BOOT input");
    }

    boot_button_t button = {0};
    demo_state_t demo = {.clock_seconds = CLOCK_START_SECONDS, .ball_dx = 4};
    const int64_t started_us = esp_timer_get_time();
    int64_t next_face_us = started_us + SECOND_US;
    int64_t next_ball_us = started_us + BALL_INTERVAL_US;

    ESP_RETURN_ON_ERROR(render_frame(step, &demo), TAG, "first frame");
    ESP_LOGI(TAG, "first frame sent to SSD1306");
    log_frame(step, &demo);
    if (step < STEP_SLIDESHOW) {
        return ESP_OK;
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        const int64_t now_us = esp_timer_get_time();
        bool report = false;
        bool moved = false;

        if (step >= STEP_BUTTON && boot_pressed(&button, now_us)) {
            demo.paused = !demo.paused;
            next_face_us = now_us + SECOND_US;
            next_ball_us = now_us + BALL_INTERVAL_US;
            report = true;
        }

        if (!demo.paused && now_us >= next_face_us) {
            demo.face = (demo.face + 1) % MOOD_COUNT;
            next_face_us = now_us + SECOND_US;
            report = true;
        }

        if (step >= STEP_CLOCK) {
            unsigned clock_seconds = (CLOCK_START_SECONDS + (now_us - started_us) / SECOND_US)
                                     % DAY_SECONDS;
            if (clock_seconds != demo.clock_seconds) {
                demo.clock_seconds = clock_seconds;
                report = true;
            }
        }

        if (step == STEP_BALL && !demo.paused && now_us >= next_ball_us) {
            move_ball(&demo);
            next_ball_us = now_us + BALL_INTERVAL_US;
            moved = true;
        }

        if (report || moved) {
            ESP_RETURN_ON_ERROR(render_frame(step, &demo), TAG, "frame refresh");
        }
        if (report) {
            log_frame(step, &demo);
        }
    }
}

void app_main(void)
{
    const int step = CONFIG_LESSON_OLED_STEP;
#ifdef CONFIG_LESSON_OLED_SIMPLE
    const char *module = "four-pin";
#else
    const char *module = "textbook";
#endif
    ESP_LOGI(TAG, "step=%d module=%s I2C1 SDA=%d SCL=%d address=0x3c",
             step, module, CONFIG_LESSON_OLED_SDA, CONFIG_LESSON_OLED_SCL);

    esp_err_t result = display_init();
    if (result == ESP_OK) {
        result = run_lesson(step);
    }
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "OLED demo stopped: %s", esp_err_to_name(result));
    }
}
