/**
 * @ingroup     snake_session
 * @{
 *
 * @file
 * @brief       Snake session with bots instead of a network
 *
 * @}
 */

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "bitfield.h"
#include "macros/utils.h"
#include "random.h"

#include "snake_session.h"

#define BOT_JOIN_MS     (2000U) /**< time between two bots that join */
#define BOT_WAIT        (1U)    /**< the same time again until a bot starts the match */
#define BOT_REOPEN      (40U)   /**< steps until a bot returns to the lobby */

static int _distance(uint8_t a, uint8_t b)
{
    return abs((int)(a % SNAKE_GRID_W) - (int)(b % SNAKE_GRID_W))
         + abs((int)(a / SNAKE_GRID_W) - (int)(b / SNAKE_GRID_W));
}

/* rate a step to a free cell, less is better */
static int _cost(const snake_match_t *match, const uint8_t *used,
                 unsigned player, uint8_t cell)
{
    /* cells with 0 to 4 free neighbors: stay out of dead ends */
    static const uint8_t narrow[] = { 100, 6, 0, 0, 0 };
    int cost = SNAKE_CELLS;
    unsigned free = 0;

    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        if (match->fruits[i].cell != SNAKE_CELL_NONE) {
            cost = MIN(cost, _distance(cell, match->fruits[i].cell));
        }
    }
    if (cost == 0) {
        cost = -10;     /* a fruit is worth some risk */
    }
    for (unsigned dir = SNAKE_UP; dir <= SNAKE_LEFT; dir++) {
        uint8_t neighbor = snake_neighbor(cell, dir);
        free += (neighbor != SNAKE_CELL_NONE) && !bf_isset(used, neighbor);
    }
    for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
        const snake_t *other = &match->players[i];
        if ((i != player) && (other->flags & SNAKE_FLAG_ALIVE)
            && (_distance(cell, other->head) == 1)) {
            cost += 20; /* another snake could move there, too */
        }
    }
    /* a bit of indecision keeps two bots from blocking each other forever */
    return cost + narrow[free] + random_uint32_range(0, 2);
}

static void _steer_bot(snake_match_t *match, unsigned player)
{
    BITFIELD(used, SNAKE_CELLS);
    snake_dir_t best_dir = match->players[player].dir;
    int best = INT_MAX;

    snake_mark(match, used);
    for (unsigned dir = SNAKE_UP; dir <= SNAKE_LEFT; dir++) {
        uint8_t cell = snake_neighbor(match->players[player].head, dir);
        if ((cell == SNAKE_CELL_NONE) || bf_isset(used, cell)) {
            continue;
        }
        int cost = _cost(match, used, player, cell);
        if (cost < best) {
            best = cost;
            best_dir = dir;
        }
    }
    snake_turn(match, player, best_dir);
}

void snake_session_host(snake_session_t *session, uint32_t now)
{
    snake_open(&session->match);
    session->me = snake_join(&session->match);
    session->host = true;
    session->updated = now;
}

void snake_session_join(snake_session_t *session, uint32_t now)
{
    /* the first player is the bot that has opened the lobby */
    snake_session_host(session, now);
    session->me = snake_join(&session->match);
    session->host = false;
}

bool snake_session_can_proceed(const snake_session_t *session)
{
    const snake_match_t *match = &session->match;

    return session->host && ((match->phase == SNAKE_LOBBY) || (match->phase == SNAKE_OVER)
                             || !(match->players[session->me].flags & SNAKE_FLAG_ALIVE));
}

void snake_session_proceed(snake_session_t *session, uint32_t now)
{
    if (!snake_session_can_proceed(session)) {
        return;
    }
    if (session->match.phase == SNAKE_LOBBY) {
        snake_start(&session->match);
    }
    else {
        snake_reopen(&session->match);
    }
    session->updated = now;
}

void snake_session_turn(snake_session_t *session, snake_dir_t dir)
{
    snake_turn(&session->match, session->me, dir);
}

int snake_session_update(snake_session_t *session, uint32_t now)
{
    snake_match_t *match = &session->match;
    uint32_t period = (match->phase == SNAKE_LOBBY) ? BOT_JOIN_MS
                                                    : CONFIG_SNAKE_STEP_MS;

    if (now - session->updated < period) {
        return 0;
    }
    session->updated += period;

    if (match->phase == SNAKE_LOBBY) {
        if ((snake_join(match) < 0) && !session->host && (++match->timer > BOT_WAIT)) {
            snake_start(match);
        }
        return 1;
    }
    if ((match->phase == SNAKE_OVER) && !session->host
        && (match->timer >= BOT_REOPEN)) {
        snake_reopen(match);
        return 1;
    }
    if (match->phase == SNAKE_RUNNING) {
        for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
            if ((i != session->me) && (match->players[i].flags & SNAKE_FLAG_ALIVE)) {
                _steer_bot(match, i);
            }
        }
    }
    snake_step(match);
    return 1;
}

void snake_session_leave(snake_session_t *session)
{
    /* the bots do not have to know it */
    memset(session, 0, sizeof(*session));
}
