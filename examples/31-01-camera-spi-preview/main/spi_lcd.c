#include "spi_lcd.h"

#include <string.h>

#include "camera_board.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_lcd_ili9341.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

enum {
    LCD_DMA_ROWS = 16,
    LCD_DMA_BYTES = LCD_WIDTH * LCD_DMA_ROWS * 2,
    LCD_SPI_CLOCK_HZ = 10000000,
};

static const char *TAG = "spi_lcd";
static esp_lcd_panel_io_handle_t s_io;
static esp_lcd_panel_handle_t s_panel;
static StaticSemaphore_t s_color_done_storage;
static SemaphoreHandle_t s_color_done;
static DMA_ATTR uint8_t s_dma_pixels[LCD_DMA_BYTES];

static bool color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event,
                       void *context)
{
    (void)io;
    (void)event;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(context, &woken);
    return woken == pdTRUE;
}

esp_err_t spi_lcd_bus_init(void)
{
    s_color_done = xSemaphoreCreateBinaryStatic(&s_color_done_storage);

    const spi_bus_config_t bus = {
        .sclk_io_num = 12,
        .mosi_io_num = 11,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_DMA_BYTES,
    };
    const esp_lcd_panel_io_spi_config_t config = {
        .dc_gpio_num = 40,
        .cs_gpio_num = 21,
        .pclk_hz = LCD_SPI_CLOCK_HZ,
        .spi_mode = 0,
        .trans_queue_depth = 1,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    const esp_lcd_panel_io_callbacks_t callbacks = {.on_color_trans_done = color_done};

    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "init SPI2");
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi(SPI2_HOST, &config, &s_io), TAG, "init LCD IO");
    return esp_lcd_panel_io_register_event_callbacks(s_io, &callbacks, s_color_done);
}

esp_err_t spi_lcd_select_panel(bool ili9341)
{
    if (s_panel) {
        ESP_RETURN_ON_ERROR(esp_lcd_panel_del(s_panel), TAG, "delete LCD panel");
        s_panel = NULL;
    }
    ESP_RETURN_ON_ERROR(camera_board_reset_spi_lcd(), TAG, "release RST on U2");
    vTaskDelay(pdMS_TO_TICKS(120));

    const esp_lcd_panel_dev_config_t config = {
        .reset_gpio_num = -1,
        .rgb_ele_order = ili9341 ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB,
        .data_endian = LCD_RGB_DATA_ENDIAN_BIG,
        .bits_per_pixel = 16,
    };
    esp_err_t err = ili9341 ? esp_lcd_new_panel_ili9341(s_io, &config, &s_panel)
                           : esp_lcd_new_panel_st7789(s_io, &config, &s_panel);
    ESP_RETURN_ON_ERROR(err, TAG, "create LCD panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "initialize LCD panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(s_panel, !ili9341), TAG, "set inversion");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_swap_xy(s_panel, true), TAG, "set landscape");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(s_panel, false, true), TAG, "set scan direction");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(s_panel, true), TAG, "turn LCD on");
    ESP_LOGI(TAG, "%s configured, %dx%d, SPI %d Hz",
             ili9341 ? "ILI9341" : "ST7789", LCD_WIDTH, LCD_HEIGHT, LCD_SPI_CLOCK_HZ);
    return ESP_OK;
}

static esp_err_t push_rows(int y)
{
    ESP_RETURN_ON_ERROR(esp_lcd_panel_draw_bitmap(s_panel, 0, y, LCD_WIDTH,
                                                  y + LCD_DMA_ROWS, s_dma_pixels),
                        TAG, "queue LCD pixels");
    // SPI DMA 结束后才可覆盖这块缓冲区。
    xSemaphoreTake(s_color_done, portMAX_DELAY);
    return ESP_OK;
}

esp_err_t spi_lcd_show_frame(const uint8_t *rgb565)
{
    for (int y = 0; y < LCD_HEIGHT; y += LCD_DMA_ROWS) {
        memcpy(s_dma_pixels, rgb565 + y * LCD_WIDTH * 2, LCD_DMA_BYTES);
        ESP_RETURN_ON_ERROR(push_rows(y), TAG, "write LCD frame");
    }
    return ESP_OK;
}

esp_err_t spi_lcd_test_colors(void)
{
    const uint16_t colors[] = {0xf800, 0x07e0, 0x001f};
    for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); ++i) {
        for (size_t pixel = 0; pixel < LCD_DMA_BYTES; pixel += 2) {
            s_dma_pixels[pixel] = colors[i] >> 8;
            s_dma_pixels[pixel + 1] = colors[i] & 0xff;
        }
        for (int y = 0; y < LCD_HEIGHT; y += LCD_DMA_ROWS) {
            ESP_RETURN_ON_ERROR(push_rows(y), TAG, "draw LCD test color");
        }
        vTaskDelay(pdMS_TO_TICKS(850));
    }
    ESP_LOGI(TAG, "red, green and blue test frames sent");
    return ESP_OK;
}
