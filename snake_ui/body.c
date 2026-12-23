/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Snakes on the field
 *
 * Only the head and the tail of a snake move, the rest of the body stays where it
 * is. All positions result from the state of the match and the time since its
 * last update. A guest that only receives the state sees the same as the host.
 *
 * @}
 */

#include <string.h>

#include "macros/utils.h"

#include "ui.h"

#define SHADOW_Y        (3)     /**< distance of the shadow below a body */
#define TAIL_REST       (6)     /**< tip of a resting tail inside of its cell */
#define TAIL_TAPER      (12)    /**< length of the thin part of a tail */

/** Areas that were covered by the moving parts in the last frame */
static struct {
    const art_sprite_t *picture;    /**< picture of the head */
    lv_area_t head;
    lv_area_t tail;
    lv_area_t tongue;
    uint8_t len;
    uint8_t progress;   /**< pixels moved in the current step */
    uint8_t cell;       /**< cell of the head */
} _last[SNAKE_PLAYERS_MAX];

const int8_t ui_dir_x[] = {
    [SNAKE_UP] = 0, [SNAKE_RIGHT] = 1, [SNAKE_DOWN] = 0, [SNAKE_LEFT] = -1
};
const int8_t ui_dir_y[] = {
    [SNAKE_UP] = -1, [SNAKE_RIGHT] = 0, [SNAKE_DOWN] = 1, [SNAKE_LEFT] = 0
};

static const snake_t *_snake(const ui_t *ui, unsigned player)
{
    return &ui->session.match.players[player];
}

/* pixels that the snake has moved in the current step */
static int _progress(const ui_t *ui, unsigned player)
{
    uint32_t time = ui->now - ui->session.updated;

    if (!snake_moved(&ui->session.match, player) || (time >= CONFIG_SNAKE_STEP_MS)) {
        return ART_CELL;
    }
    return time * ART_CELL / CONFIG_SNAKE_STEP_MS;
}

/* distance of the tip of the tail from the start of the cell that it has left */
static int _tail_tip(const ui_t *ui, unsigned player)
{
    bool grew = _snake(ui, player)->flags & SNAKE_FLAG_GREW;

    return TAIL_REST + (grew ? ART_CELL : _progress(ui, player));
}

void ui_snake_position(const ui_t *ui, unsigned player, int *x, int *y)
{
    const snake_t *snake = _snake(ui, player);
    snake_dir_t back = snake_trail(snake, 0);
    int distance = ART_CELL - _progress(ui, player);

    *x = ui_cell_x(snake->head) + ART_CELL / 2 + ui_dir_x[back] * distance;
    *y = ui_cell_y(snake->head) + ART_CELL / 2 + ui_dir_y[back] * distance;
}

static void _draw_body(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player, bool shadow)
{
    const snake_t *snake = _snake(ui, player);
    int head = snake->len * ART_CELL - ART_CELL / 2 + _progress(ui, player);
    int tail = _tail_tip(ui, player);
    int x = ui_cell_x(snake->head);
    int y = ui_cell_y(snake->head) + (shadow ? SHADOW_Y : 0);
    ui_tube_t tube = {
        .skin = shadow ? NULL : art_skin[player],
        .to = snake_opposite(snake_trail(snake, 0)),
    };

    /* from the head to the cell that the tail is just leaving */
    for (int i = 0; i <= snake->len; i++) {
        int start = (snake->len - i) * ART_CELL;

        tube.from = (i < (int)SNAKE_LEN_MAX) ? snake_trail(snake, i) : snake_opposite(tube.to);
        tube.start = tail - start;
        tube.end = head - start;
        ui_tube(ctx, x, y, &tube);
        x += ui_dir_x[tube.from] * ART_CELL;
        y += ui_dir_y[tube.from] * ART_CELL;
        tube.to = snake_opposite(tube.from);
    }
}

void ui_snake_shadow(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player)
{
    if (_snake(ui, player)->len) {
        _draw_body(ui, ctx, player, true);
    }
}

void ui_snake_body(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player)
{
    if (_snake(ui, player)->len) {
        _draw_body(ui, ctx, player, false);
    }
}

/* the head looks ahead, and during the countdown to where the player wants to go */
static snake_dir_t _look(const ui_t *ui, unsigned player)
{
    const snake_t *snake = _snake(ui, player);

    return (ui->session.match.phase == SNAKE_COUNTDOWN) ? (snake_dir_t)snake->dir
                                                        : snake_opposite(snake_trail(snake, 0));
}

/* the tongue flicks from time to time, but not when the snake looks away */
static bool _tongue(const ui_t *ui, unsigned player, int *x, int *y)
{
    const snake_t *snake = _snake(ui, player);
    snake_dir_t dir = _look(ui, player);

    if (!snake->len || !(snake->flags & SNAKE_FLAG_ALIVE) || (dir == SNAKE_UP)
        || (((ui->now / 256 + player * 3) % 11) != 0)) {
        return false;
    }
    ui_snake_position(ui, player, x, y);
    *x += ui_dir_x[dir] * 14;
    *y += ui_dir_y[dir] * 10 + 3;
    return true;
}

static const art_sprite_t *_head(const ui_t *ui, unsigned player)
{
    const snake_t *snake = _snake(ui, player);
    snake_dir_t dir = _look(ui, player);
    /* directions are even if vertical and odd if horizontal */
    const art_sprite_t *moods = &art_head[(dir & 1) ? ART_LOOK_SIDE : ART_LOOK_DOWN];

    if (!(snake->flags & SNAKE_FLAG_ALIVE)) {
        /* turn to the viewer to show the dizzy face */
        return &art_head[ART_LOOK_DOWN + ART_MOOD_DIZZY];
    }
    if (dir == SNAKE_UP) {
        return &art_back[player];
    }
    if (((ui->now / 128 + player * 7) % 24) == 0) {
        return &moods[ART_MOOD_BLINK];
    }
    /* open the mouth in front of a fruit and close it when the head has arrived */
    if ((snake->flags & SNAKE_FLAG_GREW) && (_progress(ui, player) < ART_CELL / 2)) {
        return &moods[ART_MOOD_EAT];
    }
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        uint8_t fruit = ui->session.match.fruits[i].cell;
        if ((fruit != SNAKE_CELL_NONE) && (fruit == snake_neighbor(snake->head, dir))) {
            return &moods[ART_MOOD_EAT];
        }
    }
    return &moods[ART_MOOD_AWAKE];
}

void ui_snake_head(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player)
{
    const snake_t *snake = _snake(ui, player);
    const art_sprite_t *head = _head(ui, player);
    snake_dir_t dir = _look(ui, player);
    bool mirror = (dir == SNAKE_LEFT) && (snake->flags & SNAKE_FLAG_ALIVE);
    int x, y;

    if (!snake->len) {
        return;
    }
    if (_tongue(ui, player, &x, &y)) {
        ui_sprite(ctx, &art_tongue[dir & 1], x, y, 0, mirror);
    }
    ui_snake_position(ui, player, &x, &y);
    ui_sprite(ctx, head, x, y, (head == &art_back[player]) ? 0 : player, mirror);
}

void ui_snake_reset(void)
{
    memset(_last, 0, sizeof(_last));
}

/* extend an area by the part of a cell between two positions along the body */
static void _add_part(lv_area_t *area, uint8_t cell, snake_dir_t from, snake_dir_t to,
                      int start, int end)
{
    lv_area_t part = {
        .x1 = ui_cell_x(cell), .y1 = ui_cell_y(cell),
        .x2 = ui_cell_x(cell) + ART_CELL - 1, .y2 = ui_cell_y(cell) + ART_CELL - 1,
    };

    if (from == snake_opposite(to)) {
        switch (from) {
        case SNAKE_UP:
            part.y2 = part.y1 + end - 1;
            part.y1 += start;
            break;
        case SNAKE_RIGHT:
            part.x1 = part.x2 - end + 1;
            part.x2 -= start;
            break;
        case SNAKE_DOWN:
            part.y1 = part.y2 - end + 1;
            part.y2 -= start;
            break;
        case SNAKE_LEFT:
            part.x2 = part.x1 + end - 1;
            part.x1 += start;
            break;
        }
    }
    part.y2 += SHADOW_Y;
    if (area->x1 > area->x2) {
        *area = part;
    }
    else {
        _lv_area_join(area, area, &part);
    }
}

void ui_snake_frame(const ui_t *ui, unsigned player)
{
    const snake_t *snake = _snake(ui, player);
    int end = MAX(snake->len, _last[player].len);
    int tip = _tail_tip(ui, player);
    int progress = _progress(ui, player);
    uint8_t cell = snake->head;
    snake_dir_t to = snake_opposite(snake_trail(snake, 0));
    lv_area_t tail = { .x1 = 1, .x2 = 0 };
    const art_sprite_t *picture = _head(ui, player);
    int x = 0, y = 0;

    if (end == 0) {
        return;
    }
    bool tongue = _tongue(ui, player, &x, &y);
    if (tongue && (_look(ui, player) == SNAKE_LEFT)) {
        x += 2 * art_tongue->x + 1 - art_tongue->width;     /* it is mirrored */
    }
    ui_dirty_sprite(ui, &_last[player].tongue, tongue ? art_tongue : NULL, x, y);

    if ((progress == _last[player].progress) && (cell == _last[player].cell)
        && (snake->len == _last[player].len) && (picture == _last[player].picture)) {
        return;
    }
    _last[player].progress = progress;
    _last[player].cell = cell;
    _last[player].picture = picture;

    /* only the thin part of the tail changes, or what a crashed snake has lost */
    for (int i = 0; (i <= end) && (cell != SNAKE_CELL_NONE); i++) {
        snake_dir_t from = snake_trail(snake, i % SNAKE_LEN_MAX);
        int start = (snake->len - i) * ART_CELL;
        int first = (end > snake->len) ? 0 : MAX(tip - start, 0);
        int last = MIN(tip + TAIL_TAPER - start, ART_CELL);

        if (first < last) {
            _add_part(&tail, cell, from, to, first, last);
        }
        cell = snake_neighbor(cell, from);
        to = snake_opposite(from);
    }
    ui_dirty_move(ui, &_last[player].tail, &tail);
    _last[player].len = snake->len;
    /* from the top of the head to the shadow below the neck */
    ui_snake_position(ui, player, &x, &y);
    lv_area_t head = {
        .x1 = x - art_head->x, .y1 = y - art_head->y,
        .x2 = x - art_head->x + art_head->width - 1, .y2 = y + ART_CELL / 2 + SHADOW_Y - 1,
    };
    ui_dirty_move(ui, &_last[player].head, &head);
}
