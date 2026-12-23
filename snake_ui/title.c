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

#include "container.h"

#include "ui.h"

#define LOGO_Y          (50)
#define SNAKE_X         (114)
#define SNAKE_Y         (156)
#define MENU_X          (152)
#define MENU_Y          (98)
#define MENU_W          (146)
#define ENTRY_H         (24)
#define MENU_H          (2 * ENTRY_H + 10)
#define JUMP_MS         (32U)       /**< time per step of a jumping letter */
#define JUMP_LEN        (14U)       /**< steps until the letter has landed */
#define CURSOR_MS       (320U)      /**< time between two movements of the cursor */

static const char *const _entries[] = { "Host a match", "Join a match" };

/** Centers of the letters, their widths differ */
static const int16_t _logo_x[ART_LOGO_LEN] = { 57, 112, 164, 216, 263 };

static ui_actor_t _logo[ART_LOGO_LEN];
static ui_actor_t _cursor;
static unsigned _selected;

/* one letter after the other jumps, more at once would take too long to draw */
static int _logo_y(const ui_t *ui, unsigned letter)
{
    unsigned time = ((ui->now - ui->since) / JUMP_MS - letter * JUMP_LEN) % 128;

    return LOGO_Y - (int)((time < JUMP_LEN) ? time * (JUMP_LEN - time) / 7 : 0);
}

static void _enter(ui_t *ui)
{
    _selected = 0;
    ui->played = false;
    ui_say(ui, "Hello there! Shall we open our meadow, or visit a friend?");
}

static void _frame(ui_t *ui)
{
    ui_bubble_frame(ui);
    ui_meadow_frame(ui);
    for (unsigned i = 0; i < ART_LOGO_LEN; i++) {
        ui_actor_frame(ui, &_logo[i], &art_logo[i], _logo_x[i], _logo_y(ui, i), 0, false);
    }
    ui_actor_frame(ui, &_cursor, art_fruit, MENU_X + 17 + ((ui->now / CURSOR_MS) & 1),
                   MENU_Y + 5 + ENTRY_H / 2 + _selected * ENTRY_H, 0, false);
    ui_coil_frame(ui, 0, SNAKE_X, SNAKE_Y, true);
}

static void _draw(ui_t *ui, lv_draw_ctx_t *ctx)
{
    ui_meadow_draw(ctx);
    ui_sprite(ctx, art_house, 58, 136, 0, false);
    ui_address(ui, ctx, 3);
    for (unsigned i = 0; i < ART_LOGO_LEN; i++) {
        ui_actor_draw(ctx, &_logo[i]);
    }
    ui_coil_draw(ctx, 0, SNAKE_X, SNAKE_Y);

    ui_box(ctx, MENU_X, MENU_Y + 3, MENU_W, MENU_H, 20, UI_SHADE, LV_OPA_40);
    ui_box(ctx, MENU_X, MENU_Y, MENU_W, MENU_H, 20, UI_CREAM, LV_OPA_COVER);
    for (unsigned i = 0; i < ARRAY_SIZE(_entries); i++) {
        int y = MENU_Y + 5 + i * ENTRY_H;

        if (i == _selected) {
            ui_box(ctx, MENU_X + 6, y, MENU_W - 12, ENTRY_H, LV_RADIUS_CIRCLE,
                   UI_YELLOW, LV_OPA_COVER);
        }
        ui_text(ctx, MENU_X + 30, y + 4, UI_INK, _entries[i], UINT_MAX);
    }
    ui_actor_draw(ctx, &_cursor);
    ui_butterfly_draw(ctx);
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
