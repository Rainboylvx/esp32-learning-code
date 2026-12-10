#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "camera_board.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_camera.h"
#include "esp_check.h"
#include "mbedtls/base64.h"

static const char *TAG = "first_frame";

static void export_jpeg(const camera_fb_t *frame)
{
    const size_t capacity = 4 * ((frame->len + 2) / 3) + 1;
    unsigned char *encoded = malloc(capacity);
    if (encoded == NULL) {
        ESP_LOGE(TAG, "allocate JPEG transfer buffer failed");
        return;
    }

    size_t length;
    if (mbedtls_base64_encode(encoded, capacity, &length, frame->buf, frame->len) == 0) {
        printf("JPEG_BASE64 %zu %s\n", frame->len, (const char *)encoded);
        fflush(stdout);
    } else {
        ESP_LOGE(TAG, "encode JPEG for serial failed");
    }
    free(encoded);
}

static void capture_one(bool export)
{
    camera_fb_t *frame = esp_camera_fb_get();
    if (frame == NULL) {
        ESP_LOGE(TAG, "frame capture failed");
        return;
    }

    const bool jpeg = frame->format == PIXFORMAT_JPEG && frame->len >= 4 &&
                      frame->buf[0] == 0xFF && frame->buf[1] == 0xD8 &&
                      frame->buf[frame->len - 2] == 0xFF && frame->buf[frame->len - 1] == 0xD9;
    ESP_LOGI(TAG, "frame %zux%zu, %zu bytes, JPEG markers %s",
             frame->width, frame->height, frame->len, jpeg ? "OK" : "invalid");
    if (jpeg && export) {
        export_jpeg(frame);
    }
    esp_camera_fb_return(frame);
}

void app_main(void)
{
    usb_serial_jtag_driver_config_t serial_config = {
        .rx_buffer_size = 256,
        .tx_buffer_size = 2048,
    };
    ESP_RETURN_VOID_ON_ERROR(usb_serial_jtag_driver_install(&serial_config), TAG,
                             "install USB Serial/JTAG driver");
    usb_serial_jtag_vfs_use_driver();

    ESP_RETURN_VOID_ON_ERROR(camera_board_prepare(), TAG, "prepare P2 camera");
    ESP_RETURN_VOID_ON_ERROR(esp_camera_init(&dnesp32s3_camera_config), TAG, "initialize camera");

    const sensor_t *sensor = esp_camera_sensor_get();
    ESP_LOGI(TAG, "camera ready, PID=0x%x", (unsigned)sensor->id.PID);
    ESP_LOGI(TAG, "send p over USB serial to export a JPEG");
    capture_one(false);

    while (true) {
        uint8_t command;
        int received = usb_serial_jtag_read_bytes(&command, 1, pdMS_TO_TICKS(1000));
        if (received == 0) {
            capture_one(false);
        } else if (received == 1 && command == 'p') {
            // 单缓冲可能存着等待命令之前的画面。先归还一次，再导出新帧。
            camera_fb_t *queued = esp_camera_fb_get();
            if (queued != NULL) {
                esp_camera_fb_return(queued);
            }
            capture_one(true);
        }
    }
}
