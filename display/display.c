#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "container.h"
#include "macros/utils.h"
#include "mutex.h"
#include "thread.h"
#include "ztimer.h"

#include "lvgl/lvgl.h"

#include "net/ipv6/addr.h"
#include "net/netif.h"

#include "buttons_params.h"
#include "display.h"
#include "snake_ui.h"
#include "vibration_params.h"

#define DISPLAY_STACKSIZE       (3 * 1024)
#define DISPLAY_STATUS_MS       50
#define DISPLAY_IPV6_MS         1000
#define DISPLAY_STATUS_MAX_LEN  128
#define DISPLAY_HOLD_MS         1000    /* holding OK for this time goes back */

static mutex_t status_lock = MUTEX_INIT;
static char status_buf[DISPLAY_STATUS_MAX_LEN];
static bool status_pending;
static char display_stack[DISPLAY_STACKSIZE];

static void _update_status(lv_timer_t *timer)
{
    (void)timer;

    static char text[DISPLAY_STATUS_MAX_LEN];
    bool pending = false;

    mutex_lock(&status_lock);
    if (status_pending) {
        memcpy(text, status_buf, sizeof(text));
        status_pending = false;
        pending = true;
    }
    mutex_unlock(&status_lock);

    if (pending) {
        snake_ui_say(text);
    }
}

static void _update_ipv6(lv_timer_t *timer)
{
    (void)timer;

    ipv6_addr_t addrs[4];
    ssize_t num = netifs_get_ipv6(addrs, ARRAY_SIZE(addrs));

    for (ssize_t i = 0; i < num; i++) {
        if (ipv6_addr_is_global(&addrs[i])) {
            char addr_str[IPV6_ADDR_MAX_STR_LEN];

            ipv6_addr_to_str(addr_str, &addrs[i], sizeof(addr_str));
            snake_ui_set_address(addr_str);
            return;
        }
    }
    snake_ui_set_address("IPv6: waiting");
}

/* Called once per frame. This is slow enough to ignore bouncing contacts. */
static void _poll_buttons(void)
{
    static uint16_t held_ms[ARRAY_SIZE(buttons_params)];

    for (unsigned i = 0; i < ARRAY_SIZE(buttons_params); i++) {
        uint8_t key = buttons_params[i].key;
        unsigned before = held_ms[i];
        unsigned now = 0;

        if (!gpio_read(buttons_params[i].pin)) {
            now = MIN(before + CONFIG_SNAKE_UI_FRAME_MS, DISPLAY_HOLD_MS);
        }
        held_ms[i] = now;

        if (key != SNAKE_KEY_OK) {
            if (now && !before) {
                snake_ui_key(key);
            }
        }
        else if (!now && before && (before < DISPLAY_HOLD_MS)) {
            snake_ui_key(SNAKE_KEY_OK);
        }
        else if ((now == DISPLAY_HOLD_MS) && (before < DISPLAY_HOLD_MS)) {
            snake_ui_key(SNAKE_KEY_BACK);
        }
    }
}

static void *_display_thread(void *arg)
{
    (void)arg;
    uint32_t wakeup = ztimer_now(ZTIMER_MSEC);

    while (1) {
        _poll_buttons();
        lv_timer_handler();
        gpio_write(VIBRATION_PIN, snake_ui_vibrates());
        ztimer_periodic_wakeup(ZTIMER_MSEC, &wakeup, CONFIG_SNAKE_UI_FRAME_MS);
    }
    return NULL;
}

void display_start(void)
{
    if (lv_disp_get_default() == NULL) {
        puts("display: no display initialized");
        return;
    }

    for (unsigned i = 0; i < ARRAY_SIZE(buttons_params); i++) {
        gpio_init(buttons_params[i].pin, buttons_params[i].mode);
    }
    gpio_init(VIBRATION_PIN, GPIO_OUT);
    gpio_clear(VIBRATION_PIN);
    snake_ui_init();
    lv_timer_create(_update_status, DISPLAY_STATUS_MS, NULL);
    lv_timer_create(_update_ipv6, DISPLAY_IPV6_MS, NULL);

    thread_create(display_stack, sizeof(display_stack),
                  THREAD_PRIORITY_MAIN - 1, THREAD_CREATE_WOUT_YIELD,
                  _display_thread, NULL, "lvgl");
}

void display_set_status(const char *text)
{
    mutex_lock(&status_lock);
    strncpy(status_buf, text, sizeof(status_buf) - 1);
    status_buf[sizeof(status_buf) - 1] = '\0';
    status_pending = true;
    mutex_unlock(&status_lock);
}

void display_set_statusf(const char *fmt, ...)
{
    va_list args;

    mutex_lock(&status_lock);
    va_start(args, fmt);
    vsnprintf(status_buf, sizeof(status_buf), fmt, args);
    va_end(args);
    status_pending = true;
    mutex_unlock(&status_lock);
}
