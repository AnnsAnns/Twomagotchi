/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Lobby scene: players come together
 *
 * @}
 */

#include "ui.h"

#define PLACE_X(player)     (46 + (int)(player) * 76)
#define PLACE_Y             (116)

static unsigned _joined(const ui_t *ui)
{
    unsigned joined = 0;

    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        joined += ui->session.match.players[i].flags & SNAKE_FLAG_JOINED;
    }
    return joined;
}

static void _enter(ui_t *ui)
{
    ui->selected = _joined(ui);
    if (ui->session.host) {
        ui_say(ui, "Our meadow is open! Let's see who comes by...");
    }
    else {
        ui_say(ui, "Welcome to %c%s%c's meadow! The match starts soon.",
               UI_PLAYER_CHAR(0), ui_names[0], UI_PLAIN_CHAR);
    }
}

static void _frame(ui_t *ui)
{
    if (ui->session.match.phase != SNAKE_LOBBY) {
        ui_show(ui, &ui_match);
        return;
    }
    if (_joined(ui) > ui->selected) {
        unsigned player = ui->selected++;

        ui_dirty(ui, PLACE_X(player) - 32, PLACE_Y - 44, 64, 80);
        ui_effect(ui, art_puff, PLACE_X(player), PLACE_Y - 14);
        ui_say(ui, "%c%s%c is here! %s", UI_PLAYER_CHAR(player), ui_names[player],
               UI_PLAIN_CHAR, ui->session.host ? "Press OK to start the match." : "");
    }
    ui_bubble_frame(ui);
    ui_meadow_frame(ui);
    for (unsigned i = 0; i < ui->selected; i++) {
        ui_coil_frame(ui, i, PLACE_X(i), PLACE_Y + 4);
    }
    ui_effects_frame(ui);
}

static void _draw(ui_t *ui, lv_draw_ctx_t *ctx)
{
    ui_meadow_draw(ui, ctx);
    ui_sprite(ctx, art_house, UI_WIDTH / 2, 104, 0, false);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        bool me = (i == ui->session.me);

        ui_sprite(ctx, art_stump, PLACE_X(i), PLACE_Y, 0, false);
        if (ui->session.match.players[i].flags & SNAKE_FLAG_JOINED) {
            ui_coil_draw(ui, ctx, i, PLACE_X(i), PLACE_Y + 4, i == 0);
            ui_box(ctx, PLACE_X(i) - 29, PLACE_Y + 17, 58, 18, LV_RADIUS_CIRCLE,
                   me ? UI_ORANGE : UI_CREAM, LV_OPA_COVER);
            ui_text_center(ctx, PLACE_X(i), PLACE_Y + 19, me ? UI_WHITE : UI_INK, ui_names[i]);
        }
    }
    ui_effects_draw(ui, ctx);
    ui_bubble_draw(ui, ctx, ui_names[0]);
}

static void _key(ui_t *ui, snake_key_t key)
{
    if (key == SNAKE_KEY_BACK) {
        ui_show(ui, &ui_title);
    }
    else if (key == SNAKE_KEY_OK) {
        snake_session_proceed(&ui->session, ui->now);
    }
}

const ui_scene_t ui_lobby = { .enter = _enter, .frame = _frame, .draw = _draw, .key = _key };
