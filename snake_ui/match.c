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
#define VIBRATE_GO_MS   (200U)      /**< time to vibrate at the start */
#define VIBRATE_EAT_MS  (80U)       /**< time to vibrate for each fruit */
#define VIBRATE_OUCH_MS (400U)      /**< time to vibrate after a crash */
#define MARKER_W        (46)
#define OUCH_MS         (1500U)     /**< time to show where the own snake has crashed */
#define HINT_Y          (217)
#define HINT_W          (90)
#define RESULT_STEPS    (6U)        /**< steps between the end and the result */

/** What the last frame has shown, to find out what has changed */
static struct {
    snake_match_t match;
    BITFIELD(trampled, SNAKE_CELLS);    /**< cells without plants */
    uint32_t fruit_since[SNAKE_FRUITS]; /**< time when a fruit appeared */
    lv_area_t fruit[SNAKE_FRUITS];
    lv_area_t count;
    lv_area_t marker;
    uint32_t count_since;               /**< time when the number appeared */
    uint32_t crashed;                   /**< time when the own snake has crashed */
    const char *mark;                   /**< text at the own snake, NULL for none */
    bool hint;                          /**< tells that the player can go on */
    uint8_t number;                     /**< picture of the countdown, 0xff for none */
} _last;

/* fruits fall from a tree and later jump from time to time */
static int _fruit_y(const ui_t *ui, unsigned fruit)
{
    static const int8_t fall[] = { -26, -20, -12, 0, -5, -7, -5, 0, -2, -2 };
    static const int8_t jump[] = { -2, -4, -5, -4, -2 };
    unsigned time = (ui->now - _last.fruit_since[fruit]) / 33;

    if (time < ARRAY_SIZE(fall)) {
        return fall[time];
    }
    time = (time + fruit * 31) % 90;
    return (time < ARRAY_SIZE(jump)) ? jump[time] : 0;
}

static int _count_y(const ui_t *ui)
{
    static const int8_t fall[] = { -14, -8, -2, 3, 1 };
    unsigned time = (ui->now - _last.count_since) / 33;

    /* "Go!" does not fall: all snakes start to move in the same frame */
    return COUNT_Y + (((time < ARRAY_SIZE(fall)) && (_last.number > 0)) ? fall[time] : 0);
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

/* center and upper border of the marker, returns true if it is below the head to
 * keep the badges visible */
static bool _marker_position(const ui_t *ui, int *x, int *y)
{
    int bounce = ((ui->now / 260) & 1) * 2;

    ui_snake_position(ui, ui->session.me, x, y);
    *x = LV_CLAMP(MARKER_W / 2, *x, UI_WIDTH - MARKER_W / 2);
    if (*y < BADGE_Y + BADGE_H + 34) {
        *y += 14 - bounce;
        return true;
    }
    *y -= 34 - bounce;
    return false;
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

static void _draw_hedge(lv_draw_ctx_t *ctx)
{
    /* the bushes hide no more than the border of the outer cells */
    static const lv_area_t inside = {
        .x1 = UI_FIELD_X + ART_CELL, .x2 = UI_WIDTH - UI_FIELD_X - ART_CELL - 1,
        .y1 = UI_FIELD_Y + ART_CELL, .y2 = UI_HEIGHT - UI_FIELD_X - ART_CELL - 1,
    };

    if (_lv_area_is_in(ctx->clip_area, &inside, 0)) {
        return;
    }
    ui_box(ctx, UI_FIELD_X, UI_FIELD_Y, UI_WIDTH - 2 * UI_FIELD_X, 5, 0, UI_SHADE, LV_OPA_40);
    ui_box(ctx, 0, 0, UI_WIDTH, UI_FIELD_Y, 0, UI_RGB(0x8fd2f7), LV_OPA_COVER);
    for (int x = 14; x < UI_WIDTH; x += 58) {
        ui_sprite(ctx, art_grove, x, UI_FIELD_Y - 14, 0, x & 2);
    }
    for (int side = 0; side < 2; side++) {
        ui_box(ctx, side * (UI_WIDTH - UI_FIELD_X), UI_FIELD_Y, UI_FIELD_X,
               UI_HEIGHT - UI_FIELD_Y, 0, UI_RGB(0x2b7a42), LV_OPA_COVER);
        ui_box(ctx, 0, side ? UI_HEIGHT - UI_FIELD_X : UI_FIELD_Y - 12, UI_WIDTH,
               side ? UI_FIELD_X : 12, 0, UI_RGB(0x2b7a42), LV_OPA_COVER);
    }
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
               (i == ui->session.me) ? UI_YELLOW : alive ? UI_CREAM : UI_RGB(0xd5dccb),
               LV_OPA_COVER);
        ui_sprite(ctx, &art_head[alive ? ART_MOOD_AWAKE : ART_MOOD_DIZZY], x + 14, BADGE_Y + 12,
                  i, false);
        ui_text_center(ctx, x + SCORE_X, SCORE_Y, UI_INK, score);
    }
}

static void _draw(ui_t *ui, lv_draw_ctx_t *ctx)
{
    const snake_match_t *match = &ui->session.match;
    int x, y;

    _draw_field(ui, ctx);
    _draw_hedge(ctx);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        ui_snake_shadow(ui, ctx, i);
    }
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        if (match->fruits[i].cell != SNAKE_CELL_NONE) {
            x = ui_cell_x(match->fruits[i].cell) + ART_CELL / 2;
            y = ui_cell_y(match->fruits[i].cell) + ART_CELL / 2;
            ui_sprite(ctx, art_shadow, x, y + 6, 0, false);
            ui_sprite(ctx, &art_fruit[match->fruits[i].kind], x, y + _fruit_y(ui, i), 0, false);
        }
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        ui_snake_body(ui, ctx, i);
    }
    ui_effects_draw(ctx, art_spark);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        ui_snake_head(ui, ctx, i);
    }
    ui_effects_draw(ctx, art_puff);
    _draw_badges(ui, ctx);
    if (_last.mark) {
        bool below = _marker_position(ui, &x, &y);

        ui_tag(ctx, x, y, MARKER_W, UI_YELLOW, below);
        ui_text_center(ctx, x, y + (below ? 6 : 2), UI_INK, _last.mark);
    }
    if (_last.hint) {
        ui_box(ctx, (UI_WIDTH - HINT_W) / 2, HINT_Y, HINT_W, 20, LV_RADIUS_CIRCLE, UI_YELLOW,
               LV_OPA_COVER);
        ui_text_center(ctx, UI_WIDTH / 2, HINT_Y + 3, UI_INK, "OK: go on");
    }
    if (_last.number != UINT8_MAX) {
        const art_sprite_t *number = &art_count[_last.number];
        ui_sprite(ctx, number, (UI_WIDTH - number->width) / 2, _count_y(ui), 0, false);
    }
}

static void _frame_fruits(ui_t *ui)
{
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        const snake_fruit_t *fruit = &ui->session.match.fruits[i];
        int x = ui_cell_x(fruit->cell) + ART_CELL / 2;
        int y = ui_cell_y(fruit->cell) + ART_CELL / 2;

        if (fruit->cell != _last.match.fruits[i].cell) {
            if (ui->session.match.phase == SNAKE_RUNNING) {
                uint8_t eaten = _last.match.fruits[i].cell;
                ui_effect(ui, art_spark, ui_cell_x(eaten) + ART_CELL / 2,
                          ui_cell_y(eaten) + ART_CELL / 2);
            }
            _last.fruit_since[i] = ui->now;
        }
        if (fruit->cell == SNAKE_CELL_NONE) {
            ui_dirty_sprite(ui, &_last.fruit[i], NULL, 0, 0);
            continue;
        }
        /* from the top of the fruit to the end of its shadow */
        lv_area_t area = { .x1 = x - art_fruit->x, .y1 = y + _fruit_y(ui, i) - art_fruit->y,
                           .x2 = x - art_fruit->x + art_fruit->width - 1, .y2 = y + 9 };
        if (memcmp(&area, &_last.fruit[i], sizeof(area)) != 0) {
            ui_dirty_move(ui, &_last.fruit[i], &area);
        }
    }
}

static void _frame_count(ui_t *ui)
{
    const snake_match_t *match = &ui->session.match;
    uint8_t number = UINT8_MAX;

    if (match->phase == SNAKE_COUNTDOWN) {
        number = (match->timer + COUNT_STEPS - 1) / COUNT_STEPS;
    }
    else if ((_last.number != UINT8_MAX)
             && ((_last.number > 0) || (ui->now - _last.count_since < GO_MS))) {
        number = 0;
    }
    bool changed = number != _last.number;
    if (changed) {
        _last.number = number;
        _last.count_since = ui->now;
    }
    const art_sprite_t *sprite = (number != UINT8_MAX) ? &art_count[number] : NULL;
    if (!sprite || changed || (_last.count.y1 != _count_y(ui))) {
        ui_dirty_sprite(ui, &_last.count, sprite,
                        sprite ? (UI_WIDTH - sprite->width) / 2 : 0, _count_y(ui));
    }
}

/* show the own snake during the countdown, and later where it has crashed */
static void _frame_marker(ui_t *ui)
{
    const snake_match_t *match = &ui->session.match;
    const char *mark = NULL;
    bool hint = false;
    int x, y;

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
        _marker_position(ui, &x, &y);
        lv_area_t area = { .x1 = x - MARKER_W / 2, .y1 = y,
                           .x2 = x + MARKER_W / 2 - 1, .y2 = y + UI_TAG_H - 1 };
        if ((mark != _last.mark) || (area.y1 != _last.marker.y1)) {
            ui_dirty_move(ui, &_last.marker, &area);
        }
    }
    else {
        ui_dirty_sprite(ui, &_last.marker, NULL, 0, 0);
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
    _last.number = UINT8_MAX;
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
                      ui_cell_x(snake->head) + ART_CELL / 2 + ui_dir_x[snake->dir] * 11,
                      ui_cell_y(snake->head) + ART_CELL / 2 + ui_dir_y[snake->dir] * 11);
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
