#include <stdbool.h>
#include <stdint.h>

#include "camera_board.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "jpeg_decoder.h"
#include "spi_lcd.h"

static const char *TAG = "camera_preview";
static const gpio_num_t BOOT_KEY = GPIO_NUM_0;

static esp_err_t decode_frame(uint8_t *pixels)
{
    camera_fb_t *frame = esp_camera_fb_get();
    if (frame == NULL) {
        return ESP_ERR_TIMEOUT;
    }

    esp_jpeg_image_cfg_t decode = {
        .indata = frame->buf,
        .indata_size = frame->len,
        .outbuf = pixels,
        .outbuf_size = LCD_FRAME_BYTES,
        .out_format = JPEG_IMAGE_FORMAT_RGB565,
        .out_scale = JPEG_IMAGE_SCALE_0,
        .flags.swap_color_bytes = 1,
    };
    esp_jpeg_image_output_t info;
    esp_err_t err = esp_jpeg_decode(&decode, &info);
    esp_camera_fb_return(frame);
    if (err != ESP_OK) {
        return err;
    }
    return info.width == LCD_WIDTH && info.height == LCD_HEIGHT ? ESP_OK : ESP_ERR_INVALID_SIZE;
}

void app_main(void)
{
    const gpio_config_t key_config = {
        .pin_bit_mask = 1ULL << BOOT_KEY,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_RETURN_VOID_ON_ERROR(gpio_config(&key_config), TAG, "configure BOOT key");
    ESP_RETURN_VOID_ON_ERROR(spi_lcd_bus_init(), TAG, "initialize SPI LCD bus");

    bool ili9341 = false;
    ESP_RETURN_VOID_ON_ERROR(spi_lcd_select_panel(ili9341), TAG, "select starting LCD driver");
    ESP_RETURN_VOID_ON_ERROR(spi_lcd_test_colors(), TAG, "show test colors");

    ESP_RETURN_VOID_ON_ERROR(camera_board_prepare(), TAG, "prepare P2 camera");
    ESP_RETURN_VOID_ON_ERROR(esp_camera_init(&dnesp32s3_camera_config), TAG, "initialize camera");
    uint8_t *pixels = heap_caps_malloc(LCD_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (pixels == NULL) {
        ESP_LOGE(TAG, "allocate full RGB565 frame in PSRAM failed");
        return;
    }

    ESP_LOGI(TAG, "preview running; press BOOT to switch ST7789 / ILI9341");
    bool was_pressed = false;
    unsigned frames = 0;
    int64_t window_start = esp_timer_get_time();
    while (true) {
        const bool pressed = gpio_get_level(BOOT_KEY) == 0;
        if (pressed && !was_pressed) {
            ili9341 = !ili9341;
            ESP_RETURN_VOID_ON_ERROR(spi_lcd_select_panel(ili9341), TAG, "switch LCD driver");
            ESP_RETURN_VOID_ON_ERROR(spi_lcd_test_colors(), TAG, "show test colors");
            window_start = esp_timer_get_time();
            frames = 0;
        }
        was_pressed = pressed;

        esp_err_t err = decode_frame(pixels);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "camera frame skipped: %s", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(40));
            continue;
        }
        ESP_RETURN_VOID_ON_ERROR(spi_lcd_show_frame(pixels), TAG, "send RGB565 frame to LCD");
        ++frames;

        const int64_t now = esp_timer_get_time();
        if (now - window_start >= 2000000) {
            const double fps = frames * 1000000.0 / (now - window_start);
            ESP_LOGI(TAG, "%u RGB565 frames sent to LCD, %.1f fps", frames, fps);
            window_start = now;
            frames = 0;
        }
    }
}
