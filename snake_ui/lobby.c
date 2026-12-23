/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Lobby scene: players come together
 *
 * @}
 */

#include <stdio.h>
#include <string.h>

#include "ui.h"

#define PLACE_X(player)     (46 + (int)(player) * 76)
#define PLACE_Y             (128)
#define NAME_Y              (PLACE_Y - 66)
#define NAME_W              (60)
#define DUST_MS             (180U)      /**< time that dust hides who comes or leaves */

/** Stumps with the players that the display shows */
static struct {
    uint32_t since;     /**< time when the player came or left */
    bool joined;
    bool visible;       /**< follows when the dust settles */
} _places[SNAKE_PLAYERS_MAX];

static bool _joined(const ui_t *ui, unsigned player)
{
    return ui->session.match.players[player].flags & SNAKE_FLAG_JOINED;
}

static void _enter(ui_t *ui)
{
    unsigned me = ui->session.me;

    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        _places[i].joined = _joined(ui, i);
        _places[i].visible = _places[i].joined;
    }
    if (ui->played) {
        ui_say(ui, "That was fun!\nShall we play again?");
    }
    else if (ui->session.host) {
        ui_say(ui, "Our meadow is open!\nLet's see who comes by...");
    }
    else {
        ui_say(ui, "Welcome to our meadow, %c%s%c!\nThe match starts soon.",
               UI_PLAYER_CHAR(me), ui_names[me], UI_PLAIN_CHAR);
    }
}

static void _frame_place(ui_t *ui, unsigned player)
{
    int x = PLACE_X(player);

    if (_joined(ui, player) != _places[player].joined) {
        _places[player].joined = !_places[player].joined;
        _places[player].since = ui->now;
        ui_effect(ui, art_puff, x - 15, PLACE_Y - 2);
        ui_effect(ui, art_puff, x + 15, PLACE_Y - 2);
        ui_effect(ui, art_puff, x, PLACE_Y - 20);
        /* the number of players, all digits have the same width */
        ui_dirty(ui, UI_WIDTH / 2, UI_BANNER_Y, UI_WIDTH / 4, UI_BANNER_H);
        ui_say(ui, "%c%s%c %s", UI_PLAYER_CHAR(player), ui_names[player], UI_PLAIN_CHAR,
               _places[player].joined ? "is here!" : "has left us.");
    }
    if ((_places[player].visible != _places[player].joined)
        && (ui->now - _places[player].since >= DUST_MS)) {
        _places[player].visible = _places[player].joined;
        ui_dirty(ui, x - NAME_W / 2, NAME_Y, NAME_W, PLACE_Y + 12 - NAME_Y);
    }
}

static void _frame(ui_t *ui)
{
    if (ui->session.match.phase != SNAKE_LOBBY) {
        ui_show(ui, &ui_match);
        return;
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        _frame_place(ui, i);
    }
    ui_bubble_frame(ui);
    ui_meadow_frame(ui);
    ui_effects_frame(ui);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        if (_places[i].visible) {
            ui_coil_frame(ui, i, PLACE_X(i), PLACE_Y + 4, i == 0);
        }
    }
}

static void _draw(ui_t *ui, lv_draw_ctx_t *ctx)
{
    char title[32];

    ui_meadow_draw(ctx);
    ui_sprite(ctx, art_house, UI_WIDTH / 2, 104, 0, false);
    if (ui_rows_visible(ctx, UI_BANNER_Y, UI_BANNER_H)) {
        snprintf(title, sizeof(title), "%s's meadow   %u/%u", ui_names[0],
                 snake_count(&ui->session.match, SNAKE_FLAG_JOINED), SNAKE_PLAYERS_MAX);
        ui_banner(ctx, title, ui_colors[0]);
    }
    if (ui->session.host) {
        ui_address(ui, ctx, UI_BANNER_Y + UI_BANNER_H + 4);
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        ui_sprite(ctx, art_stump, PLACE_X(i), PLACE_Y, 0, false);
        if (_places[i].visible) {
            ui_coil_draw(ctx, i, PLACE_X(i), PLACE_Y + 4);
            ui_tag(ctx, PLACE_X(i), NAME_Y, NAME_W,
                   (i == ui->session.me) ? UI_YELLOW : UI_CREAM, false);
            ui_text_center(ctx, PLACE_X(i), NAME_Y + 2, ui_colors[i], ui_names[i]);
        }
    }
    ui_effects_draw(ctx, art_puff);
    ui_butterfly_draw(ctx);
    ui_bubble_draw(ui, ctx, 0, ui->session.host ? "OK: start" : "Hold OK: leave");
}

const ui_scene_t ui_lobby = {
    .enter = _enter, .frame = _frame, .draw = _draw, .key = ui_key_proceed,
};
