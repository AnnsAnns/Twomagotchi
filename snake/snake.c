/**
 * @ingroup     snake
 * @{
 *
 * @file
 * @brief       Snake rules implementation
 *
 * @}
 */

#include <assert.h>
#include <errno.h>
#include <string.h>

#include "bitfield.h"
#include "container.h"
#include "random.h"

#include "snake.h"

/** Start cells of the heads. All snakes have a long and free way ahead. */
static const struct {
    uint8_t x;
    uint8_t y;
    uint8_t dir;
} _starts[SNAKE_PLAYERS_MAX] = {
    { .x = 4, .y = 1, .dir = SNAKE_RIGHT },
    { .x = SNAKE_GRID_W - 5, .y = SNAKE_GRID_H - 2, .dir = SNAKE_LEFT },
    { .x = SNAKE_GRID_W - 5, .y = 4, .dir = SNAKE_LEFT },
    { .x = 4, .y = SNAKE_GRID_H - 5, .dir = SNAKE_RIGHT },
};

const int8_t snake_dir_x[] = {
    [SNAKE_UP] = 0, [SNAKE_RIGHT] = 1, [SNAKE_DOWN] = 0, [SNAKE_LEFT] = -1
};
const int8_t snake_dir_y[] = {
    [SNAKE_UP] = -1, [SNAKE_RIGHT] = 0, [SNAKE_DOWN] = 1, [SNAKE_LEFT] = 0
};

uint8_t snake_neighbor(uint8_t cell, snake_dir_t dir)
{
    /* a step over the left or top border wraps around to a huge number */
    unsigned x = cell % SNAKE_GRID_W + snake_dir_x[dir];
    unsigned y = cell / SNAKE_GRID_W + snake_dir_y[dir];

    if ((x >= SNAKE_GRID_W) || (y >= SNAKE_GRID_H)) {
        return SNAKE_CELL_NONE;
    }
    return y * SNAKE_GRID_W + x;
}

static void _mark_snake(const snake_t *snake, unsigned len, uint8_t *cells)
{
    uint8_t cell = snake->head;

    for (unsigned i = 0; (i < len) && (cell != SNAKE_CELL_NONE); i++) {
        bf_set(cells, cell);
        cell = snake_neighbor(cell, snake_trail(snake, i));
    }
}

void snake_mark(const snake_match_t *match, uint8_t *cells)
{
    memset(cells, 0, (SNAKE_CELLS + 7) / 8);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        const snake_t *snake = &match->players[i];
        if (snake->flags & SNAKE_FLAG_ALIVE) {
            _mark_snake(snake, snake->len, cells);
        }
    }
}

static void _place_fruit(snake_match_t *match, snake_fruit_t *fruit)
{
    BITFIELD(used, SNAKE_CELLS);

    snake_mark(match, used);
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        if (match->fruits[i].cell != SNAKE_CELL_NONE) {
            bf_set(used, match->fruits[i].cell);
        }
    }
    unsigned free = SNAKE_CELLS - bf_popcnt(used, SNAKE_CELLS);

    fruit->cell = SNAKE_CELL_NONE;
    if (free == 0) {
        return;
    }
    unsigned skip = random_uint32_range(0, free);
    for (unsigned cell = 0; cell < SNAKE_CELLS; cell++) {
        if (!bf_isset(used, cell) && (skip-- == 0)) {
            fruit->cell = cell;
            break;
        }
    }
    fruit->kind = random_uint32_range(0, SNAKE_FRUIT_KINDS);
}

static snake_fruit_t *_fruit_at(snake_match_t *match, uint8_t cell)
{
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        if ((cell != SNAKE_CELL_NONE) && (match->fruits[i].cell == cell)) {
            return &match->fruits[i];
        }
    }
    return NULL;
}

void snake_open(snake_match_t *match)
{
    memset(match, 0, sizeof(*match));
    match->seed = random_uint32();
}

void snake_reopen(snake_match_t *match)
{
    snake_match_t old = *match;

    snake_open(match);
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        match->players[i].flags = old.players[i].flags & SNAKE_FLAG_JOINED;
    }
}

int snake_join(snake_match_t *match)
{
    if (match->phase != SNAKE_LOBBY) {
        return -EBUSY;
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        if (!(match->players[i].flags & SNAKE_FLAG_JOINED)) {
            match->players[i].flags = SNAKE_FLAG_JOINED;
            return i;
        }
    }
    return -ENOSPC;
}

void snake_start(snake_match_t *match)
{
    if (match->phase != SNAKE_LOBBY) {
        return;
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        snake_t *snake = &match->players[i];
        if (!(snake->flags & SNAKE_FLAG_JOINED)) {
            continue;
        }
        snake->flags |= SNAKE_FLAG_ALIVE;
        snake->head = _starts[i].y * SNAKE_GRID_W + _starts[i].x;
        snake->len = SNAKE_LEN_START;
        snake->dir = _starts[i].dir;
        snake->next = _starts[i].dir;
        /* repeat the direction to the tail in all four entries of each byte */
        memset(snake->trail, snake_opposite(_starts[i].dir) * 0x55,
               sizeof(snake->trail));
    }
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        match->fruits[i].cell = SNAKE_CELL_NONE;
    }
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        _place_fruit(match, &match->fruits[i]);
    }
    match->phase = SNAKE_COUNTDOWN;
    match->timer = SNAKE_COUNTDOWN_STEPS;
}

void snake_turn(snake_match_t *match, unsigned player, snake_dir_t dir)
{
    assert(player < SNAKE_PLAYERS_MAX);
    snake_t *snake = &match->players[player];
    snake_dir_t heading = snake_opposite(snake_trail(snake, 0));

    /* directions are even if vertical and odd if horizontal */
    if ((dir ^ snake->dir) & 1) {
        if (snake->dir == heading) {
            snake->dir = dir;
        }
        snake->next = dir;
    }
    else if ((snake->dir != heading) && (snake->next == snake->dir)) {
        /* turn to the other side instead, the snake has not moved yet */
        snake->dir = dir;
        snake->next = dir;
    }
}

static void _advance(snake_t *snake, uint8_t cell)
{
    uint8_t carry = snake_opposite(snake->dir);

    for (unsigned i = 0; i < ARRAY_SIZE(snake->trail); i++) {
        uint8_t last = snake->trail[i] >> 6;
        snake->trail[i] = (snake->trail[i] << 2) | carry;
        carry = last;
    }
    snake->head = cell;
    snake->dir = snake->next;
}

static void _move_snakes(snake_match_t *match)
{
    BITFIELD(blocked, SNAKE_CELLS) = { 0 };
    uint8_t target[SNAKE_PLAYERS_MAX];

    /* All snakes move at the same time: first find out where everybody goes and
     * which cells stay covered. The last segment leaves its cell, unless the
     * snake grows. */
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        snake_t *snake = &match->players[i];

        target[i] = SNAKE_CELL_NONE;
        snake->flags &= ~(SNAKE_FLAG_GREW | SNAKE_FLAG_LAST);
        if (!(snake->flags & SNAKE_FLAG_ALIVE)) {
            continue;
        }
        target[i] = snake_neighbor(snake->head, snake->dir);
        if (_fruit_at(match, target[i]) && (snake->len < SNAKE_LEN_MAX)) {
            snake->flags |= SNAKE_FLAG_GREW;
        }
        _mark_snake(snake, snake->len - !(snake->flags & SNAKE_FLAG_GREW), blocked);
    }

    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        snake_t *snake = &match->players[i];

        if (!(snake->flags & SNAKE_FLAG_ALIVE)) {
            continue;
        }
        bool crash = (target[i] == SNAKE_CELL_NONE) || bf_isset(blocked, target[i]);
        for (unsigned j = 0; j < SNAKE_PLAYERS_MAX; j++) {
            crash |= (j != i) && (target[j] == target[i]);
        }
        if (crash) {
            snake->flags = SNAKE_FLAG_JOINED | SNAKE_FLAG_LAST;
        }
        else {
            snake->len += !!(snake->flags & SNAKE_FLAG_GREW);
            _advance(snake, target[i]);
        }
    }

    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        snake_t *snake = &match->players[i];
        snake_fruit_t *fruit = _fruit_at(match, target[i]);

        if (fruit && (snake->flags & SNAKE_FLAG_ALIVE)) {
            snake->score += (snake->score < UINT8_MAX);
            _place_fruit(match, fruit);
        }
    }
}

unsigned snake_count(const snake_match_t *match, uint8_t flag)
{
    unsigned count = 0;

    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        count += !!(match->players[i].flags & flag);
    }
    return count;
}

void snake_step(snake_match_t *match)
{

    match->steps++;
    if (match->phase == SNAKE_COUNTDOWN) {
        if (--match->timer > 0) {
            return;
        }
        match->phase = SNAKE_RUNNING;
    }

    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        snake_t *snake = &match->players[i];
        /* crashed snakes disappear, starting at the tail */
        if (!(snake->flags & SNAKE_FLAG_ALIVE)) {
            snake->len -= (snake->len + 7) / 8;
        }
    }
    if (match->phase != SNAKE_RUNNING) {
        match->timer += (match->timer < UINT8_MAX);
        return;
    }

    _move_snakes(match);
    unsigned alive = snake_count(match, SNAKE_FLAG_ALIVE);
    if ((alive == 0) || ((alive == 1) && (snake_count(match, SNAKE_FLAG_JOINED) > 1))) {
        match->phase = SNAKE_OVER;
    }
}

int snake_winner(const snake_match_t *match)
{
    int winner = -1;
    int best = -1;

    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        const snake_t *snake = &match->players[i];

        if (snake->flags & SNAKE_FLAG_ALIVE) {
            return i;
        }
        if (!(snake->flags & SNAKE_FLAG_LAST)) {
            continue;
        }
        if (snake->score > best) {
            best = snake->score;
            winner = i;
        }
        else if (snake->score == best) {
            winner = -1;
        }
    }
    return winner;
}
