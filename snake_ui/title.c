/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Title scene: host or join a match
 *
 * @}
 */

#include <limits.h>
#include <string.h>

#include "container.h"

#include "ui.h"

#define LOGO_X(letter)  (_logo_x[letter])
#define LOGO_Y          (50)
#define SNAKE_X         (114)
#define SNAKE_Y         (156)
#define MENU_X          (152)
#define MENU_Y          (98)
#define MENU_W          (146)
#define ENTRY_H         (24)
#define MENU_H          (2 * ENTRY_H + 10)

static const char *const _entries[] = { "Host a match", "Join a match" };

/** Centers of the letters, their widths differ */
static const int16_t _logo_x[ART_LOGO_LEN] = { 57, 112, 164, 216, 263 };

static lv_area_t _logo[ART_LOGO_LEN];
static lv_area_t _cursor;
static unsigned _selected;

/* one letter after the other jumps, more at once would take too long to draw */
static int _logo_y(const ui_t *ui, unsigned letter)
{
    int time = ((ui->now - ui->since) / 32 - letter * 14) % 128;

    return LOGO_Y - ((time < 14) ? time * (14 - time) / 7 : 0);
}

static void _cursor_position(const ui_t *ui, int *x, int *y)
{
    *x = MENU_X + 17 + ((ui->now / 320) & 1);
    *y = MENU_Y + 5 + ENTRY_H / 2 + _selected * ENTRY_H;
}

static void _enter(ui_t *ui)
{
    _selected = 0;
    ui->played = false;
    memset(_logo, 0, sizeof(_logo));
    ui_say(ui, "Hello there! Shall we open our meadow, or visit a friend?");
}

static void _frame(ui_t *ui)
{
    int x, y;

    ui_bubble_frame(ui);
    ui_meadow_frame(ui);
    for (unsigned i = 0; i < ART_LOGO_LEN; i++) {
        if (_logo_y(ui, i) != _logo[i].y1 + art_logo->y) {
            ui_dirty_sprite(ui, &_logo[i], &art_logo[i], LOGO_X(i), _logo_y(ui, i));
        }
    }
    _cursor_position(ui, &x, &y);
    if ((_cursor.x1 != x - art_fruit->x) || (_cursor.y1 != y - art_fruit->y)) {
        ui_dirty_sprite(ui, &_cursor, art_fruit, x, y);
    }
    ui_coil_frame(ui, 0, SNAKE_X, SNAKE_Y);
}

static void _draw(ui_t *ui, lv_draw_ctx_t *ctx)
{
    int x, y;

    ui_meadow_draw(ui, ctx);
    ui_sprite(ctx, art_house, 62, 136, 0, false);
    ui_address(ui, ctx, 3);
    for (unsigned i = 0; i < ART_LOGO_LEN; i++) {
        ui_sprite(ctx, &art_logo[i], LOGO_X(i), _logo_y(ui, i), 0, false);
    }
    ui_coil_draw(ui, ctx, 0, SNAKE_X, SNAKE_Y, true, false);

    ui_box(ctx, MENU_X, MENU_Y + 3, MENU_W, MENU_H, 20, UI_SHADE, LV_OPA_40);
    ui_box(ctx, MENU_X, MENU_Y, MENU_W, MENU_H, 20, UI_CREAM, LV_OPA_COVER);
    for (unsigned i = 0; i < ARRAY_SIZE(_entries); i++) {
        y = MENU_Y + 5 + i * ENTRY_H;
        if (i == _selected) {
            ui_box(ctx, MENU_X + 6, y, MENU_W - 12, ENTRY_H, LV_RADIUS_CIRCLE,
                   UI_YELLOW, LV_OPA_COVER);
        }
        ui_text(ctx, MENU_X + 30, y + 4, UI_INK, _entries[i], UINT_MAX);
    }
    _cursor_position(ui, &x, &y);
    ui_sprite(ctx, art_fruit, x, y, 0, false);
    ui_bubble_draw(ui, ctx, 0, "Press OK");
}

static void _key(ui_t *ui, snake_key_t key)
{
    if (key == SNAKE_KEY_OK) {
        if (_selected == 0) {
            snake_session_host(&ui->session, ui->now);
        }
        else {
            snake_session_join(&ui->session, ui->now);
        }
        ui_show(ui, &ui_lobby);
    }
    else if ((key == SNAKE_KEY_UP) || (key == SNAKE_KEY_DOWN)) {
        _selected = !_selected;
        ui_dirty(ui, MENU_X, MENU_Y, MENU_W, MENU_H);
    }
}

const ui_scene_t ui_title = { .enter = _enter, .frame = _frame, .draw = _draw, .key = _key };
