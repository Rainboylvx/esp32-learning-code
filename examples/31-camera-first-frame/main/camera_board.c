#include "camera_board.h"

#include "driver/i2c_master.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

enum {
    XL9555_OUTPUT_PORT0 = 0x02,
    XL9555_OUTPUT_PORT1 = 0x03,
    XL9555_CONFIG_PORT0 = 0x06,
    XL9555_CONFIG_PORT1 = 0x07,
    CAMERA_PWDN = 1 << 4,
    CAMERA_RESET = 1 << 5,
    CAMERA_CONTROL_PINS = CAMERA_PWDN | CAMERA_RESET,
    SPI_LCD_RESET = 1 << 2,
    I2C_TIMEOUT_MS = 50,
};

static const char *TAG = "camera_board";

// DNESP32S3 的 P2，复位和待机由扩展器控制，模块自带时钟。
const camera_config_t dnesp32s3_camera_config = {
    .pin_pwdn = -1,
    .pin_reset = -1,
    .pin_xclk = -1,
    .pin_sccb_sda = 39,
    .pin_sccb_scl = 38,
    .pin_d0 = 4,
    .pin_d1 = 5,
    .pin_d2 = 6,
    .pin_d3 = 7,
    .pin_d4 = 15,
    .pin_d5 = 16,
    .pin_d6 = 17,
    .pin_d7 = 18,
    .pin_vsync = 47,
    .pin_href = 48,
    .pin_pclk = 45,
    .xclk_freq_hz = 24000000,
    .pixel_format = PIXFORMAT_JPEG,
    .frame_size = FRAMESIZE_QVGA,
    .jpeg_quality = 12,
    .fb_count = 1,
    .fb_location = CAMERA_FB_IN_PSRAM,
    .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
};

static esp_err_t update_port(i2c_master_dev_handle_t io, uint8_t reg,
                              uint8_t mask, uint8_t value)
{
    uint8_t old_value;
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(io, &reg, 1, &old_value, 1,
                                                  I2C_TIMEOUT_MS),
                        TAG, "read XL9555 register 0x%02x", reg);

    const uint8_t packet[] = {reg, (old_value & ~mask) | (value & mask)};
    return i2c_master_transmit(io, packet, sizeof(packet), I2C_TIMEOUT_MS);
}

static esp_err_t release_camera_reset(i2c_master_dev_handle_t io)
{
    // 先设输出锁存器，切换为输出时，PWDN 和 RESET 都从低电平开始。
    ESP_RETURN_ON_ERROR(update_port(io, XL9555_OUTPUT_PORT0, CAMERA_CONTROL_PINS, 0),
                        TAG, "set camera control levels");
    ESP_RETURN_ON_ERROR(update_port(io, XL9555_CONFIG_PORT0, CAMERA_CONTROL_PINS, 0),
                        TAG, "set camera control pins as outputs");
    vTaskDelay(pdMS_TO_TICKS(30));
    ESP_RETURN_ON_ERROR(update_port(io, XL9555_OUTPUT_PORT0, CAMERA_RESET, CAMERA_RESET),
                        TAG, "release camera reset");
    vTaskDelay(pdMS_TO_TICKS(30));
    return ESP_OK;
}

static esp_err_t pulse_spi_lcd_reset(i2c_master_dev_handle_t io)
{
    ESP_RETURN_ON_ERROR(update_port(io, XL9555_OUTPUT_PORT1, SPI_LCD_RESET, 0),
                        TAG, "set SPI LCD reset low");
    ESP_RETURN_ON_ERROR(update_port(io, XL9555_CONFIG_PORT1, SPI_LCD_RESET, 0),
                        TAG, "set SPI LCD reset pin as output");
    vTaskDelay(pdMS_TO_TICKS(30));
    return update_port(io, XL9555_OUTPUT_PORT1, SPI_LCD_RESET, SPI_LCD_RESET);
}

static esp_err_t configure_expander(esp_err_t (*configure)(i2c_master_dev_handle_t))
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_41,
        .scl_io_num = GPIO_NUM_42,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
    };
    const i2c_device_config_t io_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x20,
        .scl_speed_hz = 100000,
    };

    i2c_master_bus_handle_t bus;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), TAG, "create board I2C bus");

    i2c_master_dev_handle_t io;
    esp_err_t result = i2c_master_bus_add_device(bus, &io_config, &io);
    if (result == ESP_OK) {
        result = configure(io);
        ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_master_bus_rm_device(io));
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_del_master_bus(bus));
    return result;
}

esp_err_t camera_board_prepare(void)
{
    return configure_expander(release_camera_reset);
}

esp_err_t camera_board_reset_spi_lcd(void)
{
    return configure_expander(pulse_spi_lcd_reset);
}
