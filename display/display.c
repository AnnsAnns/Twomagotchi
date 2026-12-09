#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "kernel_defines.h"
#include "thread.h"
#include "ztimer.h"

#include "lvgl/lvgl.h"
#include "lvgl_riot.h"

#include "net/netif.h"
#include "net/ipv6/addr.h"

#include "display.h"

#define DISPLAY_STACKSIZE   (2 * 1024)
#define DISPLAY_REFRESH_MS  50
#define DISPLAY_STATUS_MS   50
#define DISPLAY_IPV6_MS     1000

static lv_obj_t *status_label;
static lv_obj_t *ipv6_label;
static volatile bool ping_pending;
static char display_stack[DISPLAY_STACKSIZE];

static void _update_status(lv_timer_t *timer)
{
    (void)timer;

    if (ping_pending) {
        ping_pending = false;
        lv_label_set_text(status_label, "Pinged.");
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
    lv_label_set_text(status_label, "Hello World");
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

void display_show_pinged(void)
{
    ping_pending = true;
}
