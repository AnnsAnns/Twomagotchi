/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Snakes on the field, and resting snakes
 *
 * On the field, only the head and the tail of a snake move, the rest of the body
 * stays where it is. All positions result from the state of the match and the time
 * since its last update. A guest that only receives the state sees the same as the
 * host.
 *
 * @}
 */

#include <string.h>

#include "macros/utils.h"

#include "ui.h"

#define SHADOW_Y        (3)     /**< distance of the shadow below a body */
#define TAIL_REST       (6)     /**< tip of a resting tail inside of its cell */
#define TAIL_TAPER      (12)    /**< length of the thin part of a tail */
#define FACE_Y          (25)    /**< height of a resting head above the ground */
#define BREATH_MS       (600U)  /**< time between two movements of a resting head */
#define BLINK_MS        (130U)  /**< time to close the eyes, or to flick the tongue */

/** Moving parts of the snakes on the field */
static struct {
    ui_actor_t head;
    ui_actor_t tongue;
    lv_area_t neck;     /**< end of the body, its shadow is visible below the head */
    lv_area_t tail;
    uint8_t len;
    uint8_t progress;   /**< pixels moved in the current step */
    uint8_t cell;       /**< cell of the head */
} _last[SNAKE_PLAYERS_MAX];

/** Heads of the resting snakes */
static ui_actor_t _faces[SNAKE_PLAYERS_MAX];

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

    *x = ui_cell_x(snake->head) + ART_CELL / 2 + snake_dir_x[back] * distance;
    *y = ui_cell_y(snake->head) + ART_CELL / 2 + snake_dir_y[back] * distance;
}

void ui_snake_body(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player, bool shadow)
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

    if (!snake->len) {
        return;
    }
    /* from the head to the cell that the tail is just leaving */
    for (int i = 0; i <= snake->len; i++) {
        int start = (snake->len - i) * ART_CELL;

        tube.from = (i < (int)SNAKE_LEN_MAX) ? snake_trail(snake, i) : snake_opposite(tube.to);
        tube.start = tail - start;
        tube.end = head - start;
        ui_tube(ctx, x, y, &tube);
        x += snake_dir_x[tube.from] * ART_CELL;
        y += snake_dir_y[tube.from] * ART_CELL;
        tube.to = snake_opposite(tube.from);
    }
}

/* the head looks ahead, and during the countdown to where the player wants to go */
static snake_dir_t _look(const ui_t *ui, unsigned player)
{
    const snake_t *snake = _snake(ui, player);

    return (ui->session.match.phase == SNAKE_COUNTDOWN) ? (snake_dir_t)snake->dir
                                                        : snake_opposite(snake_trail(snake, 0));
}

/* the snakes blink from time to time, but not all at once */
static bool _blinks(const ui_t *ui, unsigned player)
{
    return ((ui->now / BLINK_MS + player * 7) % 25) == 0;
}

static const art_sprite_t *_picture(const ui_t *ui, unsigned player)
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
    if (_blinks(ui, player)) {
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

void ui_snake_head(lv_draw_ctx_t *ctx, unsigned player)
{
    ui_actor_draw(ctx, &_last[player].tongue);
    ui_actor_draw(ctx, &_last[player].head);
}

void ui_snake_reset(void)
{
    memset(_last, 0, sizeof(_last));
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        _last[i].neck = _last[i].tail = ui_nowhere;
    }
}

static void _frame_head(const ui_t *ui, unsigned player)
{
    const snake_t *snake = _snake(ui, player);
    const art_sprite_t *head = snake->len ? _picture(ui, player) : NULL;
    const art_sprite_t *tongue = NULL;
    snake_dir_t dir = _look(ui, player);
    bool alive = snake->flags & SNAKE_FLAG_ALIVE;
    bool mirror = alive && (dir == SNAKE_LEFT);
    int x, y;

    ui_snake_position(ui, player, &x, &y);
    /* the tongue flicks from time to time, but not when the snake looks away */
    if (alive && (dir != SNAKE_UP) && ((ui->now / (2 * BLINK_MS) + player * 3) % 11 == 0)) {
        tongue = &art_tongue[dir & 1];
    }
    ui_actor_frame(ui, &_last[player].tongue, tongue, x + snake_dir_x[dir] * 14,
                   y + snake_dir_y[dir] * 10 + 3, 0, mirror);
    ui_actor_frame(ui, &_last[player].head, head, x, y,
                   (head == &art_back[player]) ? 0 : player, mirror);
}

/* area of a cell between two positions along the body, counted from the tail */
static lv_area_t _part(int x, int y, snake_dir_t from, bool bend, int start, int end)
{
    int first = ((from == SNAKE_RIGHT) || (from == SNAKE_DOWN)) ? ART_CELL - end : start;
    int w = ART_CELL;
    int h = ART_CELL;

    if (bend) {
        /* rather the whole cell */
    }
    else if (from & 1) {
        x += first;
        w = end - start;
    }
    else {
        y += first;
        h = end - start;
    }
    return (lv_area_t){ .x1 = x, .y1 = y, .x2 = x + w - 1, .y2 = y + h - 1 + SHADOW_Y };
}

/* only the ends of the body move, or a crashed snake has lost some cells */
static void _frame_body(const ui_t *ui, unsigned player)
{
    const snake_t *snake = _snake(ui, player);
    int progress = _progress(ui, player);
    int tip = _tail_tip(ui, player);
    int len = MAX(snake->len, _last[player].len);
    int x, y;
    snake_dir_t to = snake_opposite(snake_trail(snake, 0));
    lv_area_t neck = ui_nowhere;
    lv_area_t tail = ui_nowhere;

    if ((progress == _last[player].progress) && (snake->head == _last[player].cell)
        && (snake->len == _last[player].len)) {
        return;
    }
    if (snake->len) {
        ui_snake_position(ui, player, &x, &y);
        lv_area_set(&neck, x - ART_CELL / 2, y, x + ART_CELL / 2 - 1,
                    y + ART_CELL / 2 + SHADOW_Y - 1);
    }
    x = ui_cell_x(snake->head);
    y = ui_cell_y(snake->head);
    for (int i = 0; i <= len; i++) {
        snake_dir_t from = snake_trail(snake, i % SNAKE_LEN_MAX);
        int start = (snake->len - i) * ART_CELL;
        int first = (len > snake->len) ? 0 : MAX(tip - start, 0);
        int last = MIN(tip + TAIL_TAPER - start, ART_CELL);

        if (first < last) {
            lv_area_t part = _part(x, y, from, (from ^ to) & 1, first, last);
            if (tail.x2 < 0) {
                tail = part;
            }
            _lv_area_join(&tail, &tail, &part);
        }
        x += snake_dir_x[from] * ART_CELL;
        y += snake_dir_y[from] * ART_CELL;
        to = snake_opposite(from);
    }
    ui_dirty_move(ui, &_last[player].neck, &neck);
    ui_dirty_move(ui, &_last[player].tail, &tail);
    _last[player].progress = progress;
    _last[player].cell = snake->head;
    _last[player].len = snake->len;
}

void ui_snake_frame(const ui_t *ui, unsigned player)
{
    _frame_head(ui, player);
    _frame_body(ui, player);
}

int ui_coil_frame(const ui_t *ui, unsigned player, int x, int y, bool talks)
{
    /* breathing: the heads slowly move by one pixel, one after the other */
    unsigned breath = (ui->now + player * BREATH_MS / SNAKE_PLAYERS_MAX) / BREATH_MS;
    unsigned mood = ART_MOOD_AWAKE;

    if (_blinks(ui, player)) {
        mood = ART_MOOD_BLINK;
    }
    else if (talks && ui->text[ui->typed] && ((ui->typed / 3) & 1)) {
        /* open and close the mouth as long as there are characters to come */
        mood = ART_MOOD_EAT;
    }
    y -= FACE_Y - (breath & 1);
    ui_actor_frame(ui, &_faces[player], &art_face[mood], x, y, player, false);
    return y;
}

void ui_coil_draw(lv_draw_ctx_t *ctx, unsigned player, int x, int y)
{
    ui_sprite(ctx, &art_coil[player], x, y, 0, false);
    ui_actor_draw(ctx, &_faces[player]);
}
