/**
 * @file
 * @brief       Simulator for the user interface of the snake game
 *
 * Without a video device (`SDL_VIDEODRIVER=dummy`) the time only advances on
 * command. The same script always results in the same pictures.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "async_read.h"
#include "container.h"
#include "random.h"
#include "sdl/sdl.h"
#include "shell.h"
#include "ztimer.h"

#include "snake_session.h"
#include "snake_ui.h"

#define WIDTH           (320)
#define HEIGHT          (240)

/* time to draw and send a frame, measured on the board */
#define FRAME_US        (1000)  /**< time for each frame */
#define AREA_US         (600)   /**< time for each area */
#define PIXEL_NS        (3600)  /**< time for each pixel */

static bool _window;                        /* play in a window, or only run scripts */
static uint32_t _now;                       /* current time in milliseconds */
static unsigned _lost;                      /* states of the match to skip */
static lv_color_t _screen[HEIGHT * WIDTH];  /* content of the display */
static struct {
    uint32_t frames;
    uint32_t late;                          /* frames with a transfer that takes too long */
    uint32_t pixels;
    uint32_t areas;
    uint32_t areas_max;                     /* LVGL can only handle LV_INV_BUF_SIZE */
    uint32_t busy;                          /* time for all frames in microseconds */
    uint32_t busy_max;                      /* longest frame in microseconds */
    uint32_t busy_time;                     /* time of the longest frame */
} _stats;

int __real_snake_session_update(snake_session_t *session, uint32_t now);

/* replace the clock of LVGL */
uint32_t __wrap_lv_tick_get(void)
{
    return _now;
}

uint32_t __wrap_lv_tick_elaps(uint32_t since)
{
    return _now - since;
}

/* some states of the match get lost on their way to the display */
int __wrap_snake_session_update(snake_session_t *session, uint32_t now)
{
    int res = __real_snake_session_update(session, now);

    for (; _lost && (res > 0) && (session->match.phase != SNAKE_LOBBY); _lost--) {
        session->updated -= CONFIG_SNAKE_STEP_MS;
        res = __real_snake_session_update(session, now);
    }
    return res;
}

static void _flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)
{
    size_t width = lv_area_get_width(area);

    for (int y = area->y1; y <= area->y2; y++) {
        memcpy(&_screen[y * WIDTH + area->x1], &pixels[(y - area->y1) * width],
               width * sizeof(lv_color_t));
    }
    _stats.pixels += lv_area_get_size(area);
    _stats.areas++;
    if (_window) {
        sdl_display_flush(driver, area, pixels);
    }
    else {
        lv_disp_flush_ready(driver);
    }
}

static void _render_start(lv_disp_drv_t *driver)
{
    (void)driver;
    _stats.areas_max = LV_MAX(_stats.areas_max, lv_disp_get_default()->inv_p);
}

static void _frame(void)
{
    uint32_t pixels = _stats.pixels;
    uint32_t areas = _stats.areas;

    _now += CONFIG_SNAKE_UI_FRAME_MS;
    lv_timer_handler();

    uint32_t busy = FRAME_US + (_stats.areas - areas) * AREA_US
                  + (_stats.pixels - pixels) * PIXEL_NS / 1000;
    _stats.frames++;
    _stats.late += (busy > CONFIG_SNAKE_UI_FRAME_MS * 1000);
    _stats.busy += busy;
    if (busy > _stats.busy_max) {
        _stats.busy_max = busy;
        _stats.busy_time = _now;
    }
}

static int _cmd_run(int argc, char **argv)
{
    uint32_t end = _now + ((argc > 1) ? atoi(argv[1]) : 0);

    while ((int32_t)(end - _now) > 0) {
        _frame();
    }
    return 0;
}

static int _save(const char *path, const lv_color_t *pixels)
{
    FILE *file = fopen(path, "wb");

    if (!file) {
        printf("cannot write %s\n", path);
        return 1;
    }
    fprintf(file, "P6 %d %d 255\n", WIDTH, HEIGHT);
    for (unsigned i = 0; i < WIDTH * HEIGHT; i++) {
        lv_color32_t color = { .full = lv_color_to32(pixels[i]) };
        uint8_t rgb[] = { color.ch.red, color.ch.green, color.ch.blue };
        fwrite(rgb, sizeof(rgb), 1, file);
    }
    return fclose(file);
}

static int _cmd_shot(int argc, char **argv)
{
    return (argc > 1) ? _save(argv[1], _screen) : 1;
}

/* Each frame only draws what has changed. The result has to be the same as if the
 * whole display was drawn again. */
/* press a key about twice per second, and sometimes miss some steps of the match */
static void _press_random_key(void)
{
    uint32_t value = random_uint32();
    unsigned key = (value >> 8) % 32;

    if ((value % 16) == 0) {
        /* mostly directions, because all other keys end the match */
        snake_ui_key((key <= SNAKE_KEY_BACK) ? key : key % 4);
    }
    if ((value % 256) == 1) {
        _lost = key % 6;
    }
}

static int _cmd_check(int argc, char **argv)
{
    static lv_color_t before[HEIGHT * WIDTH];
    static lv_color_t partial[HEIGHT * WIDTH];
    uint32_t end = _now + ((argc > 1) ? atoi(argv[1]) : 0);
    unsigned wrong = 0;

    while ((int32_t)(end - _now) > 0) {
        lv_area_t area = { .x1 = WIDTH, .y1 = HEIGHT, .x2 = -1, .y2 = -1 };

        if (argc > 2) {
            _press_random_key();
        }
        memcpy(before, _screen, sizeof(before));
        _frame();
        memcpy(partial, _screen, sizeof(partial));
        lv_obj_invalidate(lv_scr_act());
        lv_refr_now(NULL);
        for (int i = 0; i < HEIGHT * WIDTH; i++) {
            if (abs(2 * (i % WIDTH) + 1 - WIDTH) > 2 * (int)snake_ui_visible()) {
                /* the new scene must not cover this part of the last one yet */
                _screen[i] = before[i];
            }
            if (partial[i].full != _screen[i].full) {
                area.x1 = LV_MIN(area.x1, i % WIDTH);
                area.x2 = LV_MAX(area.x2, i % WIDTH);
                area.y1 = LV_MIN(area.y1, i / WIDTH);
                area.y2 = LV_MAX(area.y2, i / WIDTH);
            }
        }
        if ((area.x2 >= 0) && (wrong++ < 5)) {
            printf("check: old pixels at %lu ms in (%d, %d) to (%d, %d)\n",
                   (unsigned long)_now, area.x1, area.y1, area.x2, area.y2);
            if (wrong == 1) {
                _save("partial.ppm", partial);
                _save("complete.ppm", _screen);
            }
        }
    }
    printf("check: %u frames with old pixels\n", wrong);
    memset(&_stats, 0, sizeof(_stats));
    return 0;
}

static int _cmd_stats(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    uint32_t frames = LV_MAX(_stats.frames, 1);

    printf("stats: %lu frames, %lu late, %lu pixels in %lu (max. %lu) areas per frame, "
           "%lu us on average, %lu us at most (at %lu ms)\n",
           (unsigned long)_stats.frames, (unsigned long)_stats.late,
           (unsigned long)(_stats.pixels / frames), (unsigned long)(_stats.areas / frames),
           (unsigned long)_stats.areas_max, (unsigned long)(_stats.busy / frames),
           (unsigned long)_stats.busy_max, (unsigned long)_stats.busy_time);
    memset(&_stats, 0, sizeof(_stats));
    return 0;
}

static int _cmd_lose(int argc, char **argv)
{
    _lost = (argc > 1) ? atoi(argv[1]) : 1;
    return 0;
}

static int _cmd_say(int argc, char **argv)
{
    snake_ui_say((argc > 1) ? argv[1] : "");
    return 0;
}

static int _cmd_seed(int argc, char **argv)
{
    random_init((argc > 1) ? atoi(argv[1]) : 0);
    return 0;
}

static const shell_command_t _commands[] = {
    { "run", "let <ms> milliseconds pass", _cmd_run },
    { "shot", "save the display to <file.ppm>", _cmd_shot },
    { "lose", "let the display miss the next <number> steps of the match", _cmd_lose },
    { "say", "show \"<text>\" in the speech bubble", _cmd_say },
    { "seed", "set the <number> that all random events depend on", _cmd_seed },
    { "stats", "print and reset the time that the board needs for the frames", _cmd_stats },
    { "check", "like run, but save partial.ppm and complete.ppm if they differ", _cmd_check },
    { NULL, NULL, NULL }
};

static void _read_keyboard(void)
{
    static const uint8_t keys[] = {
        [SNAKE_KEY_UP] = LV_KEY_UP, [SNAKE_KEY_RIGHT] = LV_KEY_RIGHT,
        [SNAKE_KEY_DOWN] = LV_KEY_DOWN, [SNAKE_KEY_LEFT] = LV_KEY_LEFT,
        [SNAKE_KEY_OK] = LV_KEY_ENTER, [SNAKE_KEY_BACK] = LV_KEY_ESC,
    };
    lv_indev_data_t data;

    /* a held key repeats faster than there are frames */
    do {
        memset(&data, 0, sizeof(data));
        sdl_keyboard_read(NULL, &data);
        for (unsigned i = 0; i < ARRAY_SIZE(keys); i++) {
            if ((data.state == LV_INDEV_STATE_PRESSED) && (data.key == keys[i])) {
                snake_ui_key((snake_key_t)i);
            }
        }
    } while (data.continue_reading);
}

int main(void)
{
    const char *driver = getenv("SDL_VIDEODRIVER");
    char line[SHELL_DEFAULT_BUFSIZE];

    /* the process that reads stdin has to end as well if the window is closed */
    atexit(native_async_read_cleanup);
    _window = !driver || strcmp(driver, "dummy");
    lv_disp_get_default()->driver->flush_cb = _flush;
    lv_disp_get_default()->driver->render_start_cb = _render_start;
    if (!_window) {
        random_init(1);
    }
    snake_ui_init();
    if (_window) {
        uint32_t wakeup = ztimer_now(ZTIMER_MSEC);

        while (1) {
            _read_keyboard();
            _frame();
            ztimer_periodic_wakeup(ZTIMER_MSEC, &wakeup, CONFIG_SNAKE_UI_FRAME_MS);
        }
    }
    snake_ui_set_address("2001:67c:254:b0b2:affe:4000:1a2b:3c4d");
    shell_run(_commands, line, sizeof(line));
    return 0;
}
