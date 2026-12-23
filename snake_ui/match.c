/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Match scene: field, snakes, fruits and scores
 *
 * @}
 */

#include <limits.h>
#include <string.h>

#include "bitfield.h"
#include "container.h"
#include "fmt.h"
#include "macros/utils.h"

#include "ui.h"

#define BADGE_PITCH     (78)
#define BADGE_Y         (4)
#define BADGE_W         (76)
#define BADGE_H         (24)
#define SCORE_X         (48)        /**< center of the score in a badge */
#define SCORE_Y         (BADGE_Y + 5)
#define SCORE_W         (26)        /**< width of three digits */
#define COUNT_Y         (96)
#define COUNT_STEPS     (5U)        /**< steps per number of the countdown */
#define GO_MS           (900U)      /**< time to show "Go!" */
#define FALL_MS         (33U)       /**< time per entry of the tables fall and jump */
#define BOUNCE_MS       (260U)      /**< time between two movements of the marker */
#define VIBRATE_GO_MS   (200U)      /**< time to vibrate at the start */
#define VIBRATE_EAT_MS  (80U)       /**< time to vibrate for each fruit */
#define VIBRATE_OUCH_MS (400U)      /**< time to vibrate after a crash */
#define MARKER_W        (46)
#define OUCH_MS         (1500U)     /**< time to show where the own snake has crashed */
#define HINT_Y          (217)
#define HINT_W          (90)
#define RESULT_STEPS    (6U)        /**< steps between the end and the result */

/** What the last frame has shown */
static struct {
    snake_match_t match;
    uint32_t fruit_since[SNAKE_FRUITS]; /**< times when the fruits appeared */
    ui_actor_t fruit[SNAKE_FRUITS];
    ui_actor_t shadow[SNAKE_FRUITS];
    ui_actor_t count;
    uint32_t count_since;               /**< time when the number appeared */
    uint32_t crashed;                   /**< time when the own snake has crashed */
    const char *mark;                   /**< text at the own snake, NULL for none */
    lv_area_t marker;                   /**< area of this text */
    bool below;                         /**< the text is below the own snake */
    bool hint;                          /**< tells that the player can go on */
    BITFIELD(trampled, SNAKE_CELLS);    /**< cells without plants */
} _last;

/* fruits fall from a tree and later jump from time to time */
static int _fruit_y(const ui_t *ui, unsigned fruit)
{
    static const int8_t fall[] = { -26, -20, -12, 0, -5, -7, -5, 0, -2, -2 };
    static const int8_t jump[] = { -2, -4, -5, -4, -2 };
    unsigned time = (ui->now - _last.fruit_since[fruit]) / FALL_MS;

    if (time < ARRAY_SIZE(fall)) {
        return fall[time];
    }
    time = (time + fruit * 31) % 90;
    return (time < ARRAY_SIZE(jump)) ? jump[time] : 0;
}

/* the badges of all players are in the center */
static int _badge_x(const ui_t *ui, unsigned player)
{
    int joined = snake_count(&ui->session.match, SNAKE_FLAG_JOINED);

    return (UI_WIDTH - joined * BADGE_PITCH) / 2 + 1 + (int)player * BADGE_PITCH;
}

static bool _alive(const snake_match_t *match, unsigned player)
{
    return match->players[player].flags & SNAKE_FLAG_ALIVE;
}

static void _draw_field(const ui_t *ui, lv_draw_ctx_t *ctx)
{
    const snake_match_t *match = &ui->session.match;
    /* first and last visible cells */
    int x1 = MAX(ctx->clip_area->x1 - UI_FIELD_X, 0) / ART_CELL;
    int y1 = MAX(ctx->clip_area->y1 - UI_FIELD_Y, 0) / ART_CELL;
    int x2 = MIN((ctx->clip_area->x2 - UI_FIELD_X) / ART_CELL, (int)SNAKE_GRID_W - 1);
    int y2 = MIN((ctx->clip_area->y2 - UI_FIELD_Y) / ART_CELL, (int)SNAKE_GRID_H - 1);

    for (int row = y1; row <= y2; row++) {
        for (int col = x1; col <= x2; col++) {
            unsigned cell = row * SNAKE_GRID_W + col;
            int x = ui_cell_x(cell);
            int y = ui_cell_y(cell);

            ui_sprite(ctx, &art_grass[match->seed % 3], x, y, cell & 1, false);
            if (bf_isset(_last.trampled, cell)) {
                continue;
            }
            /* every meadow has its own plants */
            unsigned hash = ((cell * 73 + match->seed * 31) * 2654435761U) >> 24;
            if (hash < 9) {
                ui_sprite(ctx, &art_flower[hash % 4], x + 8, y + 8, 0, false);
            }
            else if (hash < 26) {
                ui_sprite(ctx, art_clover, x + 8, y + 8, 0, false);
            }
        }
    }
}

/* sky, trees, and the dark ground below the hedge, the field covers most of it */
static void _draw_outside(lv_draw_ctx_t *ctx)
{
    ui_box(ctx, 0, 0, UI_WIDTH, UI_FIELD_Y, 0, lv_color_hex(0x8fd2f7), LV_OPA_COVER);
    for (int x = 14; x < UI_WIDTH; x += 58) {
        ui_sprite(ctx, art_grove, x, UI_FIELD_Y - 14, 0, x & 2);
    }
    ui_box(ctx, 0, UI_FIELD_Y - 12, UI_WIDTH, UI_HEIGHT, 0, lv_color_hex(0x2b7a42), LV_OPA_COVER);
}

static void _draw_hedge(lv_draw_ctx_t *ctx)
{
    ui_box(ctx, UI_FIELD_X, UI_FIELD_Y, UI_WIDTH - 2 * UI_FIELD_X, 5, 0, UI_SHADE, LV_OPA_40);
    for (int i = 0; i <= UI_WIDTH / 20; i++) {
        ui_sprite(ctx, &art_bush[(i % 3) == 1], i * 20, UI_FIELD_Y - 8, 0, false);
    }
    for (int i = 0; i <= (int)SNAKE_GRID_H; i++) {
        int y = UI_FIELD_Y + 4 + i * ART_CELL;
        ui_sprite(ctx, &art_bush[(i % 4) == 2], -4, y, 0, false);
        ui_sprite(ctx, &art_bush[(i % 4) == 0], UI_WIDTH + 3, y, 0, false);
    }
    for (int i = 0; i <= UI_WIDTH / 20; i++) {
        ui_sprite(ctx, &art_bush[(i % 4) == 3], i * 20, UI_HEIGHT + 5, 0, false);
    }
}

static void _draw_badges(const ui_t *ui, lv_draw_ctx_t *ctx)
{
    if (!ui_rows_visible(ctx, BADGE_Y, BADGE_H + 2)) {
        return;
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        const snake_t *snake = &ui->session.match.players[i];
        bool alive = _alive(&ui->session.match, i);
        int x = _badge_x(ui, i);
        char score[4];

        if (!(snake->flags & SNAKE_FLAG_JOINED)) {
            continue;
        }
        score[fmt_u16_dec(score, snake->score)] = '\0';
        ui_box(ctx, x, BADGE_Y + 2, BADGE_W, BADGE_H, LV_RADIUS_CIRCLE, UI_SHADE, LV_OPA_40);
        ui_box(ctx, x, BADGE_Y, BADGE_W, BADGE_H, LV_RADIUS_CIRCLE,
               (i == ui->session.me) ? UI_YELLOW : alive ? UI_CREAM : lv_color_hex(0xd5dccb),
               LV_OPA_COVER);
        ui_sprite(ctx, &art_head[alive ? ART_MOOD_AWAKE : ART_MOOD_DIZZY], x + 14, BADGE_Y + 12,
                  i, false);
        ui_text_center(ctx, x + SCORE_X, SCORE_Y, UI_INK, score);
    }
}

static void _draw(ui_t *ui, lv_draw_ctx_t *ctx)
{
    /* the bushes hide no more than the border of the outer cells */
    static const lv_area_t inside = {
        .x1 = UI_FIELD_X + ART_CELL, .x2 = UI_WIDTH - UI_FIELD_X - ART_CELL - 1,
        .y1 = UI_FIELD_Y + ART_CELL, .y2 = UI_HEIGHT - UI_FIELD_X - ART_CELL - 1,
    };
    bool border = !_lv_area_is_in(ctx->clip_area, &inside, 0);

    if (border) {
        _draw_outside(ctx);
    }
    _draw_field(ui, ctx);
    if (border) {
        _draw_hedge(ctx);
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        ui_snake_body(ui, ctx, i, true);
    }
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        ui_actor_draw(ctx, &_last.shadow[i]);
        ui_actor_draw(ctx, &_last.fruit[i]);
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        ui_snake_body(ui, ctx, i, false);
    }
    ui_effects_draw(ctx, art_spark);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        ui_snake_head(ctx, i);
    }
    ui_effects_draw(ctx, art_puff);
    _draw_badges(ui, ctx);
    if (_last.mark) {
        int x = _last.marker.x1 + MARKER_W / 2;

        ui_tag(ctx, x, _last.marker.y1, MARKER_W, UI_YELLOW, _last.below);
        ui_text_center(ctx, x, _last.marker.y1 + (_last.below ? 6 : 2), UI_INK, _last.mark);
    }
    if (_last.hint) {
        ui_box(ctx, (UI_WIDTH - HINT_W) / 2, HINT_Y, HINT_W, 20, LV_RADIUS_CIRCLE, UI_YELLOW,
               LV_OPA_COVER);
        ui_text_center(ctx, UI_WIDTH / 2, HINT_Y + 3, UI_INK, "OK: go on");
    }
    ui_actor_draw(ctx, &_last.count);
}

static void _frame_fruits(ui_t *ui)
{
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        const snake_fruit_t *fruit = &ui->session.match.fruits[i];
        uint8_t eaten = _last.match.fruits[i].cell;
        bool visible = fruit->cell != SNAKE_CELL_NONE;
        int x = ui_cell_x(fruit->cell) + ART_CELL / 2;
        int y = ui_cell_y(fruit->cell) + ART_CELL / 2;

        if (fruit->cell != eaten) {
            if (ui->session.match.phase == SNAKE_RUNNING) {
                ui_effect(ui, art_spark, ui_cell_x(eaten) + ART_CELL / 2,
                          ui_cell_y(eaten) + ART_CELL / 2);
            }
            _last.fruit_since[i] = ui->now;
        }
        ui_actor_frame(ui, &_last.shadow[i], visible ? art_shadow : NULL, x, y + 6, 0, false);
        ui_actor_frame(ui, &_last.fruit[i], visible ? &art_fruit[fruit->kind] : NULL,
                       x, y + _fruit_y(ui, i), 0, false);
    }
}

static void _frame_count(ui_t *ui)
{
    static const int8_t fall[] = { -14, -8, -2, 3, 1 };
    const art_sprite_t *go = &art_count[0];
    const art_sprite_t *before = _last.count.sprite;
    const art_sprite_t *number = NULL;
    int y = COUNT_Y;

    if (ui->session.match.phase == SNAKE_COUNTDOWN) {
        number = &art_count[(ui->session.match.timer + COUNT_STEPS - 1) / COUNT_STEPS];
    }
    else if (before && ((before != go) || (ui->now - _last.count_since < GO_MS))) {
        number = go;
    }
    if (number != before) {
        _last.count_since = ui->now;
    }
    unsigned time = (ui->now - _last.count_since) / FALL_MS;
    /* "Go!" does not fall: all snakes start to move in the same frame */
    if ((number != go) && (time < ARRAY_SIZE(fall))) {
        y += fall[time];
    }
    ui_actor_frame(ui, &_last.count, number, number ? (UI_WIDTH - number->width) / 2 : 0, y,
                   0, false);
}

/* show the own snake during the countdown, and later where it has crashed */
static void _frame_marker(ui_t *ui)
{
    const snake_match_t *match = &ui->session.match;
    lv_area_t marker = ui_nowhere;
    const char *mark = NULL;
    bool hint = false;

    if (match->phase == SNAKE_COUNTDOWN) {
        mark = "You";
    }
    else if (!_alive(match, ui->session.me)) {
        if (ui->now - _last.crashed < OUCH_MS) {
            /* until the head has disappeared */
            mark = match->players[ui->session.me].len ? "Ouch!" : NULL;
        }
        else {
            hint = snake_session_can_proceed(&ui->session);
        }
    }
    if (mark) {
        int bounce = ((ui->now / BOUNCE_MS) & 1) * 2;
        int x, y;

        ui_snake_position(ui, ui->session.me, &x, &y);
        x = LV_CLAMP(0, x - MARKER_W / 2, UI_WIDTH - MARKER_W);
        /* above the head, but never on top of the badges */
        _last.below = y < BADGE_Y + BADGE_H + 34;
        y += _last.below ? 14 - bounce : bounce - 34;
        lv_area_set(&marker, x, y, x + MARKER_W - 1, y + UI_TAG_H - 1);
    }
    if ((mark != _last.mark) || !_lv_area_is_equal(&marker, &_last.marker)) {
        ui_dirty_move(ui, &_last.marker, &marker);
    }
    if (hint != _last.hint) {
        ui_dirty(ui, (UI_WIDTH - HINT_W) / 2, HINT_Y, HINT_W, 20);
    }
    _last.mark = mark;
    _last.hint = hint;
}

/* the player can feel what happens to the own snake */
static void _frame_vibration(ui_t *ui)
{
    const snake_match_t *match = &ui->session.match;
    unsigned me = ui->session.me;

    if (_alive(&_last.match, me) && !_alive(match, me)) {
        ui_vibrate(ui, VIBRATE_OUCH_MS);
    }
    else if (match->players[me].score != _last.match.players[me].score) {
        ui_vibrate(ui, VIBRATE_EAT_MS);
    }
    else if ((_last.match.phase == SNAKE_COUNTDOWN) && (match->phase == SNAKE_RUNNING)) {
        ui_vibrate(ui, VIBRATE_GO_MS);
    }
}

static void _enter(ui_t *ui)
{
    ui->played = true;
    memset(&_last, 0, sizeof(_last));
    snake_mark(&ui->session.match, _last.trampled);
    _last.marker = ui_nowhere;
    ui_snake_reset();
}

static void _frame(ui_t *ui)
{
    const snake_match_t *match = &ui->session.match;

    if (match->phase == SNAKE_LOBBY) {
        ui_show(ui, &ui_lobby);
        return;
    }
    if ((_last.match.phase != SNAKE_LOBBY)
        && ((match->phase < _last.match.phase) || (match->seed != _last.match.seed))) {
        /* this is already the next match, its lobby was too short to be seen */
        ui_show(ui, &ui_match);
        return;
    }
    if ((uint8_t)(match->steps - _last.match.steps) > 1) {
        /* a guest has missed something: draw all snakes again, and also their
         * shadows below the field */
        ui_dirty(ui, UI_FIELD_X, UI_FIELD_Y, UI_WIDTH - 2 * UI_FIELD_X, UI_HEIGHT - UI_FIELD_Y);
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        const snake_t *snake = &match->players[i];
        const snake_t *before = &_last.match.players[i];

        ui_snake_frame(ui, i);
        if (snake_moved(match, i)) {
            /* the head still hides the cell that it leaves */
            bf_set(_last.trampled, snake_neighbor(snake->head, snake_trail(snake, 0)));
        }
        if (_alive(&_last.match, i) && !_alive(match, i)) {
            /* between the head and what it has hit */
            ui_effect(ui, art_puff,
                      ui_cell_x(snake->head) + ART_CELL / 2 + snake_dir_x[snake->dir] * 11,
                      ui_cell_y(snake->head) + ART_CELL / 2 + snake_dir_y[snake->dir] * 11);
            if (i == ui->session.me) {
                _last.crashed = ui->now;
            }
        }
        if ((snake->flags ^ before->flags) & SNAKE_FLAG_ALIVE) {
            ui_dirty(ui, _badge_x(ui, i), BADGE_Y, BADGE_W, BADGE_H + 2);
        }
        else if (snake->score != before->score) {
            ui_dirty(ui, _badge_x(ui, i) + SCORE_X - SCORE_W / 2, SCORE_Y, SCORE_W, UI_LINE);
        }
    }
    _frame_fruits(ui);
    _frame_count(ui);
    _frame_marker(ui);
    _frame_vibration(ui);
    ui_effects_frame(ui);
    _last.match = *match;
    if ((match->phase == SNAKE_OVER) && (match->timer >= RESULT_STEPS)) {
        ui_show(ui, &ui_result);
    }
}

static void _key(ui_t *ui, snake_key_t key)
{
    if (key <= SNAKE_KEY_LEFT) {
        snake_session_turn(&ui->session, (snake_dir_t)key);
    }
    else if (_last.hint) {
        ui_key_proceed(ui, key);
    }
}

const ui_scene_t ui_match = { .enter = _enter, .frame = _frame, .draw = _draw, .key = _key };
