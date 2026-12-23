/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Result scene: the players celebrate the winner
 *
 * @}
 */

#include <stdio.h>
#include <string.h>

#include "container.h"
#include "fmt.h"

#include "ui.h"

#define PLACE_Y         (128)
#define PLACE_PITCH     (76)
#define SCORE_Y         (PLACE_Y - 66)
#define SCORE_W         (60)
#define PETALS          (14U)
#define PETAL_MS        (33U)       /**< time to fall by at least one pixel */

static lv_area_t _petals[PETALS];

/* the stumps of all players are in the center */
static int _place_x(const ui_t *ui, unsigned player)
{
    int joined = snake_count(&ui->session.match, SNAKE_FLAG_JOINED);

    return UI_WIDTH / 2 + (2 * (int)player - joined + 1) * PLACE_PITCH / 2;
}

/* petals fall with different speeds and swing a little */
static void _petal_position(const ui_t *ui, unsigned petal, int *x, int *y)
{
    unsigned time = (ui->now - ui->since) / PETAL_MS;

    *x = (petal * 67 + 20) % UI_WIDTH + (((time / 8 + petal) & 2) ? 1 : -1);
    *y = (int)((time * (2 + petal % 2) / 2 + petal * 41) % 190) - 12;
}

static void _enter(ui_t *ui)
{
    const snake_match_t *match = &ui->session.match;
    int winner = snake_winner(match);

    memset(_petals, 0, sizeof(_petals));
    if (snake_count(match, SNAKE_FLAG_JOINED) == 1) {
        unsigned score = match->players[ui->session.me].score;
        ui_say(ui, "I found %u %s in our meadow!", score, (score == 1) ? "fruit" : "fruits");
    }
    else if (winner < 0) {
        ui_say(ui, "Nobody is left, and nobody had more fruits. What a match!");
    }
    else if (match->players[winner].flags & SNAKE_FLAG_ALIVE) {
        ui_say(ui, "Hooray, I am the last snake in the meadow!");
    }
    else {
        ui_say(ui, "Ouch! But of the last snakes, I had the most fruits!");
    }
}

static void _frame(ui_t *ui)
{
    const snake_match_t *match = &ui->session.match;

    if (match->phase != SNAKE_OVER) {
        ui_show(ui, (match->phase == SNAKE_LOBBY) ? &ui_lobby : &ui_match);
        return;
    }
    ui_bubble_frame(ui);
    ui_meadow_frame(ui);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        if (match->players[i].flags & SNAKE_FLAG_JOINED) {
            ui_coil_frame(ui, i, _place_x(ui, i), PLACE_Y + 4);
        }
    }
    for (unsigned i = 0; i < PETALS; i++) {
        int x, y;

        _petal_position(ui, i, &x, &y);
        ui_dirty_sprite(ui, &_petals[i], art_petal, x, y);
    }
}

static void _draw(ui_t *ui, lv_draw_ctx_t *ctx)
{
    const snake_match_t *match = &ui->session.match;
    int winner = snake_winner(match);
    bool alone = snake_count(match, SNAKE_FLAG_JOINED) == 1;
    char title[20] = "It's a draw!";

    ui_meadow_draw(ui, ctx);
    for (unsigned i = 0; i < PETALS; i++) {
        int x, y;

        _petal_position(ui, i, &x, &y);
        ui_sprite(ctx, art_petal, x, y, i % 4, false);
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        const snake_t *snake = &match->players[i];
        bool wins = ((int)i == winner) && !alone;
        int x = _place_x(ui, i);
        int y = SCORE_Y - (wins ? 10 : 0);
        char score[4];

        if (!(snake->flags & SNAKE_FLAG_JOINED)) {
            continue;
        }
        ui_sprite(ctx, art_stump, x, PLACE_Y, 0, false);
        ui_coil_draw(ui, ctx, i, x, PLACE_Y + 4, (int)i == LV_MAX(winner, 0), wins);
        ui_tag(ctx, x, y, SCORE_W, (i == ui->session.me) ? UI_YELLOW : UI_CREAM);
        score[fmt_u16_dec(score, snake->score)] = '\0';
        ui_sprite(ctx, art_fruit, x - 14, y + 9, 0, false);
        ui_text_center(ctx, x + 9, y + 2, UI_INK, score);
    }
    if (alone) {
        strcpy(title, "Well done!");
    }
    else if (winner >= 0) {
        bool me = (winner == ui->session.me);

        snprintf(title, sizeof(title), "%s %s!", me ? "You" : ui_names[winner],
                 me ? "win" : "wins");
    }
    ui_banner(ctx, title, ui_colors[LV_MAX(winner, 0)]);
    ui_bubble_draw(ui, ctx, LV_MAX(winner, 0));
}

static void _key(ui_t *ui, snake_key_t key)
{
    if (key == SNAKE_KEY_OK) {
        snake_session_proceed(&ui->session, ui->now);
    }
}

const ui_scene_t ui_result = { .enter = _enter, .frame = _frame, .draw = _draw, .key = _key };
