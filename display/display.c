#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "kernel_defines.h"
#include "mutex.h"
#include "thread.h"
#include "ztimer.h"

#include "lvgl/lvgl.h"

#include "net/netif.h"
#include "net/ipv6/addr.h"

#include "display.h"

#define DISPLAY_STACKSIZE       (2 * 1024)
#define DISPLAY_REFRESH_MS      50
#define DISPLAY_STATUS_MS       50
#define DISPLAY_IPV6_MS         1000
#define DISPLAY_STATUS_MAX_LEN  128

static lv_obj_t *status_label;
static lv_obj_t *ipv6_label;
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
        lv_label_set_text(status_label, text);
        lv_obj_align(status_label, LV_ALIGN_CENTER, 0, 0);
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
            if (strcmp(lv_label_get_text(ipv6_label), addr_str) != 0) {
                lv_label_set_text(ipv6_label, addr_str);
            }
            return;
        }
    }

    if (strcmp(lv_label_get_text(ipv6_label), "IPv6: waiting") != 0) {
        lv_label_set_text(ipv6_label, "IPv6: waiting");
    }
}

static bool _init_screen(void)
{
    if (lv_disp_get_default() == NULL) {
        puts("display: no display initialized");
        return false;
    }

    lv_obj_t *screen = lv_scr_act();

    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    status_label = lv_label_create(screen);
    lv_obj_set_width(status_label, lv_pct(90));
    lv_label_set_long_mode(status_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(status_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(status_label, "Hello Twomagotchi!");
    lv_obj_set_style_text_color(status_label, lv_color_white(), 0);
    lv_obj_align(status_label, LV_ALIGN_CENTER, 0, 0);

    ipv6_label = lv_label_create(screen);
    lv_label_set_text(ipv6_label, "IPv6: waiting");
    lv_obj_set_style_text_color(ipv6_label, lv_color_white(), 0);
    lv_obj_align(ipv6_label, LV_ALIGN_BOTTOM_MID, 0, -4);

    lv_timer_create(_update_status, DISPLAY_STATUS_MS, NULL);
    lv_timer_create(_update_ipv6, DISPLAY_IPV6_MS, NULL);
    return true;
}

static void *_display_thread(void *arg)
{
    (void)arg;

    while (1) {
        lv_timer_handler();
        ztimer_sleep(ZTIMER_MSEC, DISPLAY_REFRESH_MS);
    }
    return NULL;
}

void display_start(void)
{
    if (!_init_screen()) {
        return;
    }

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
