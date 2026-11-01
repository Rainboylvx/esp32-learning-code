/*
 * KEY BSP：BOOT 键的 GPIO0 轮询扫描。
 */
#pragma once

typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_BOOT_PRESS, /* BOOT 完成了一次有效按下 */
} key_event_t;

/* 配置 BOOT 键为上拉输入（原理图无外部上拉）。 */
void key_init(void);

/* 轮询一次并软件消抖；按住不放只产生一个 KEY_EVENT_BOOT_PRESS。 */
key_event_t key_scan(void);
