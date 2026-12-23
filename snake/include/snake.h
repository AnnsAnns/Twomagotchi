#pragma once

/**
 * @defgroup    snake Snake rules
 * @brief       Rules of a snake match for up to four players
 *
 * This module knows neither the display nor the network. One node hosts the
 * match: it lets players join and calls @ref snake_step at a fixed rate. All
 * other nodes only need a copy of @ref snake_match_t to show the same picture.
 *
 * @ref snake_match_t consists of bytes only. It has no pointers, no padding and
 * no byte order, so the host can send it as the payload of a single message.
 * @{
 *
 * @file
 * @brief       Snake rules API
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Time between two steps in milliseconds */
#ifndef CONFIG_SNAKE_STEP_MS
#  define CONFIG_SNAKE_STEP_MS  (200U)
#endif

#define SNAKE_GRID_W            (19U)   /**< columns of the field */
#define SNAKE_GRID_H            (12U)   /**< rows of the field */
#define SNAKE_CELLS             (SNAKE_GRID_W * SNAKE_GRID_H)   /**< all cells */
#define SNAKE_CELL_NONE         (0xffU) /**< "no cell", e.g. behind the fence */

#define SNAKE_PLAYERS_MAX       (4U)    /**< players in one match */
#define SNAKE_FRUITS            (3U)    /**< fruits on the field */
#define SNAKE_FRUIT_KINDS       (5U)    /**< different looks of a fruit */
#define SNAKE_LEN_START         (4U)    /**< segments at the start */
#define SNAKE_LEN_MAX           (64U)   /**< a snake stops growing here */
#define SNAKE_COUNTDOWN_STEPS   (15U)   /**< steps from the start to the first move */

/**
 * @name    Flags of a player
 * @{
 */
#define SNAKE_FLAG_JOINED       (1U << 0)   /**< the player takes part */
#define SNAKE_FLAG_ALIVE        (1U << 1)   /**< the snake has not crashed */
#define SNAKE_FLAG_GREW         (1U << 2)   /**< the tail stayed in place in the last step */
#define SNAKE_FLAG_LAST         (1U << 3)   /**< the snake crashed when the others last moved */
/** @} */

/** @brief Directions in clockwise order */
typedef enum {
    SNAKE_UP,
    SNAKE_RIGHT,
    SNAKE_DOWN,
    SNAKE_LEFT,
} snake_dir_t;

/** @brief Phases of a match */
typedef enum {
    SNAKE_LOBBY,        /**< players can join */
    SNAKE_COUNTDOWN,    /**< the snakes are in place and wait */
    SNAKE_RUNNING,      /**< the snakes move */
    SNAKE_OVER,         /**< the match has been decided */
} snake_phase_t;

/** @brief A player and their snake */
typedef struct {
    uint8_t flags;      /**< SNAKE_FLAG_* */
    uint8_t score;      /**< fruits eaten, stops at UINT8_MAX */
    uint8_t head;       /**< cell of the first segment */
    uint8_t len;        /**< number of segments */
    uint8_t dir;        /**< direction of the next step */
    uint8_t next;       /**< direction of the step after that */
    /** Two bits per segment: direction to the following segment. The entry of
     *  the last segment points to the cell that the tail has just left. */
    uint8_t trail[SNAKE_LEN_MAX / 4];
} snake_t;

/** @brief A fruit on the field */
typedef struct {
    uint8_t cell;       /**< position, SNAKE_CELL_NONE if the field is full */
    uint8_t kind;       /**< look, less than SNAKE_FRUIT_KINDS */
} snake_fruit_t;

/** @brief Complete state of a match */
typedef struct {
    uint8_t phase;                          /**< see @ref snake_phase_t */
    uint8_t steps;                          /**< counts all steps, wraps around */
    uint8_t timer;                          /**< steps until the first move or since the end */
    uint8_t seed;                           /**< selects the look of the field */
    snake_fruit_t fruits[SNAKE_FRUITS];     /**< fruits on the field */
    snake_t players[SNAKE_PLAYERS_MAX];     /**< players, also those not joined */
} snake_match_t;

static_assert(SNAKE_CELLS < SNAKE_CELL_NONE, "a cell must fit into one byte");
static_assert(sizeof(snake_match_t) <= 128, "keep the match in one small message");

/**
 * @brief   Open an empty lobby
 *
 * @param[out] match    match to initialize
 */
void snake_open(snake_match_t *match);

/**
 * @brief   Return to the lobby and keep the players
 *
 * @param[in,out] match match that is over
 */
void snake_reopen(snake_match_t *match);

/**
 * @brief   Add a player
 *
 * @param[in,out] match match in the lobby phase
 *
 * @return  number of the new player
 * @retval  -EBUSY      the match has already started
 * @retval  -ENOSPC     all places are taken
 */
int snake_join(snake_match_t *match);

/**
 * @brief   Put the snakes on the field and begin the countdown
 *
 * Does nothing if the match is not in the lobby phase.
 *
 * @param[in,out] match match with at least one player
 */
void snake_start(snake_match_t *match);

/**
 * @brief   Change the direction of a snake
 *
 * Up to two turns are remembered, one for each of the next two steps. Requests
 * to go on straight ahead or to turn back are ignored. Until the next step, a
 * turn can still be replaced by a turn to the other side.
 *
 * @param[in,out] match     current match
 * @param[in]     player    number of the player
 * @param[in]     dir       new direction
 */
void snake_turn(snake_match_t *match, unsigned player, snake_dir_t dir);

/**
 * @brief   Advance the match by one step
 *
 * @param[in,out] match current match
 */
void snake_step(snake_match_t *match);

/**
 * @brief   Count the players that have a flag
 *
 * @param[in] match     current match
 * @param[in] flag      one of SNAKE_FLAG_*
 *
 * @return  number of players
 */
unsigned snake_count(const snake_match_t *match, uint8_t flag);

/**
 * @brief   Check if a snake has moved in the last step
 *
 * @param[in] match     current match
 * @param[in] player    number of the player
 *
 * @return  true if the head has just come from the second segment
 */
static inline bool snake_moved(const snake_match_t *match, unsigned player)
{
    return (match->players[player].flags & SNAKE_FLAG_ALIVE)
           && ((match->phase == SNAKE_RUNNING)
               || ((match->phase == SNAKE_OVER) && (match->timer == 0)));
}

/**
 * @brief   Get the winner of a match that is over
 *
 * The last snake alive wins. If the last snakes crash at the same time, the
 * highest score of these snakes decides.
 *
 * @param[in] match     match that is over
 *
 * @return  number of the winner, negative if there is a draw
 */
int snake_winner(const snake_match_t *match);

/**
 * @brief   Mark all cells that are covered by living snakes
 *
 * @param[in]  match    current match
 * @param[out] cells    bitfield with SNAKE_CELLS entries, see bitfield.h
 */
void snake_mark(const snake_match_t *match, uint8_t *cells);

/** @brief Horizontal step to the neighbor in each @ref snake_dir_t */
extern const int8_t snake_dir_x[4];
/** @brief Vertical step to the neighbor in each @ref snake_dir_t */
extern const int8_t snake_dir_y[4];

/**
 * @brief   Get the cell next to another one
 *
 * @param[in] cell      start
 * @param[in] dir       direction to go
 *
 * @return  the neighbor, SNAKE_CELL_NONE behind the border of the field
 */
uint8_t snake_neighbor(uint8_t cell, snake_dir_t dir);

/**
 * @brief   Get the direction from a segment to the following one
 *
 * @param[in] snake     the snake
 * @param[in] segment   segment, 0 is the head
 *
 * @return  direction towards the tail
 */
static inline snake_dir_t snake_trail(const snake_t *snake, unsigned segment)
{
    return (snake_dir_t)((snake->trail[segment / 4] >> (2 * (segment % 4))) & 3);
}

/**
 * @brief   Get the opposite direction
 *
 * @param[in] dir       a direction
 *
 * @return  the direction back
 */
static inline snake_dir_t snake_opposite(snake_dir_t dir)
{
    return (snake_dir_t)(dir ^ 2);
}

#ifdef __cplusplus
}
#endif

/** @} */
